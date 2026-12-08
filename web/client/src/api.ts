import type { ParamSchema, ProbeScene, RunRequest, RunStatus } from './types';

export interface RunSubmission {
  id: string;
  status: RunStatus;
  progress: number;
  scene: string;
  events: string;
  cached: boolean;
  error?: { message?: string };
}

export interface RunStatusPayload {
  id: string;
  status: RunStatus;
  progress: number;
  error?: { code?: string; message?: string } | null;
  timingsMs?: Record<string, number>;
}

function endpoint(apiBase: string, path: string): string {
  return `${apiBase.replace(/\/$/, '')}${path}`;
}

async function parseJsonResponse<T>(response: Response, label: string): Promise<T> {
  const text = await response.text();
  let data: unknown = {};
  try {
    data = text ? JSON.parse(text) : {};
  } catch {
    throw new Error(`${label}: non-JSON gateway response`);
  }
  if (!response.ok) {
    const error = (data as { error?: { message?: string } | string }).error;
    const message = typeof error === 'string' ? error : error?.message;
    throw new Error(message ?? `${label}: HTTP ${response.status}`);
  }
  return data as T;
}

export async function fetchSchema(apiBase: string): Promise<ParamSchema> {
  return parseJsonResponse<ParamSchema>(await fetch(endpoint(apiBase, '/schema')), 'schema');
}

export async function submitRun(apiBase: string, request: RunRequest): Promise<RunSubmission> {
  const response = await fetch(endpoint(apiBase, '/runs'), {
    method: 'POST',
    headers: { 'content-type': 'application/json' },
    body: JSON.stringify({ ...request, sync: false }),
  });
  return parseJsonResponse<RunSubmission>(response, 'submit run');
}

export async function fetchRunStatus(apiBase: string, id: string): Promise<RunStatusPayload> {
  return parseJsonResponse<RunStatusPayload>(await fetch(endpoint(apiBase, `/runs/${id}`)), 'run status');
}

export async function fetchScene(apiBase: string, id: string): Promise<ProbeScene> {
  return parseJsonResponse<ProbeScene>(await fetch(endpoint(apiBase, `/runs/${id}/scene`)), 'run scene');
}

export async function cancelRun(apiBase: string, id: string): Promise<void> {
  await parseJsonResponse(await fetch(endpoint(apiBase, `/runs/${id}/cancel`), { method: 'POST' }), 'cancel run');
}

export function observeRun(apiBase: string, id: string, onUpdate: (status: RunStatusPayload) => void): () => void {
  const source = new EventSource(endpoint(apiBase, `/runs/${id}`));
  let closed = false;
  let stopped = false;
  let poll = 0;
  const finish = () => {
    if (!closed) {
      closed = true;
      source.close();
      window.clearInterval(poll);
    }
  };
  const terminal = (payload: RunStatusPayload) => payload.status === 'completed' || payload.status === 'failed' || payload.status === 'cancelled';
  source.addEventListener('status', (event) => {
    try {
      const payload = JSON.parse((event as MessageEvent).data) as RunStatusPayload;
      onUpdate(payload);
      if (terminal(payload)) finish();
    } catch {
    }
  });
  poll = window.setInterval(async () => {
    if (closed || stopped) return;
    try {
      const payload = await fetchRunStatus(apiBase, id);
      onUpdate(payload);
      if (terminal(payload)) finish();
    } catch {
    }
  }, 1500);
  source.onerror = () => {
  };
  return () => {
    stopped = true;
    window.clearInterval(poll);
    source.close();
  };
}
