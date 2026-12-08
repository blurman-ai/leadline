export type Vec2 = [number, number];
export type Vec3 = [number, number, number];
export type Rgba = [number, number, number, number];

export interface SceneProvenance {
  method: string;
  params_hash: string;
  git_describe: string;
}

export interface ProbeSurface {
  name: string;
  stage?: string | undefined;
  vertices: Vec2[];
  triangles: [number, number, number][];
  z: number[];
  _CONFIDENCE?: number[] | undefined;
  confidence?: number[] | undefined;
  color?: string | undefined;
}

export interface ProbeGrid {
  name: string;
  stage?: string | undefined;
  nx: number;
  ny: number;
  x0: number;
  y0: number;
  dx: number;
  dy: number;
  z: number[];
}

export interface ProbePrimitive {
  pts: Vec3[];
  color?: string | undefined;
  size?: number;
  label?: string;
}

export type ProbeLayerKind = 'points' | 'line' | 'polyline' | 'arrow' | 'faces' | 'label';

export interface ProbeLayer {
  name: string;
  stage?: string | undefined;
  kind: ProbeLayerKind;
  prims: ProbePrimitive[];
}

export interface ProbeLandmark {
  name: string;
  at: Vec3;
  radius: number;
}

export interface ProbeScene {
  provenance?: SceneProvenance;
  bbox: [number, number, number, number, number, number];
  stages?: string[];
  landmarks?: ProbeLandmark[];
  surfaces?: ProbeSurface[];
  grids?: ProbeGrid[];
  layers?: ProbeLayer[];
}

export interface ParamUiSpec {
  group?: string;
  min: number;
  max: number;
  step: number;
  decimals: number;
}

export interface ParamSpec {
  key: string;
  cli: string;
  type: 'double' | 'int' | 'bool';
  default: number | boolean;
  min: number;
  max: number;
  unit: string;
  meaning: string;
  citation: string;
  ui?: ParamUiSpec;
}

export interface ParamSchema {
  schema_version: number;
  git_describe: string;
  groups: Record<string, ParamSpec[]>;
}

export type ParamValues = Record<string, number | boolean>;

export interface ChartPreset {
  id: string;
  label: string;
  chart: string;
  crop?: [number, number, number, number];
  holdout: number;
  source: string;
}

export type RunStatus = 'queued' | 'preparing' | 'solving' | 'exporting' | 'completed' | 'failed' | 'cancelled';

export interface RunRequest {
  chart: string;
  method: string;
  crop: [number, number, number, number] | null;
  params: ParamValues;
  sync?: boolean;
}

export interface RunRecord {
  id: string;
  presetId: string;
  request: RunRequest;
  status: RunStatus;
  progress: number;
  createdAt: string;
  pinned: boolean;
  autoActivate?: boolean | undefined;
  scene?: ProbeScene;
  error?: string | undefined;
}

export interface SectionPoints {
  a: Vec2;
  b: Vec2;
}
