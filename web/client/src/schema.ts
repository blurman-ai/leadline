import type { ParamSchema, ParamSpec, ParamValues } from './types';

export function flattenSpecs(schema: ParamSchema): ParamSpec[] {
  return Object.keys(schema.groups)
    .sort()
    .flatMap((group) => schema.groups[group] ?? []);
}

export function schemaDefaults(schema: ParamSchema): ParamValues {
  const out: ParamValues = {};
  for (const spec of flattenSpecs(schema)) out[spec.key] = spec.default;
  return out;
}

export function canonicalParams(params: ParamValues): ParamValues {
  return Object.fromEntries(
    Object.keys(params)
      .sort()
      .map((key) => [key, params[key]])
      .filter((entry): entry is [string, number | boolean] => entry[1] !== undefined),
  );
}

export function stableParamsText(params: ParamValues): string {
  return JSON.stringify(canonicalParams(params));
}

export function validateParamValue(spec: ParamSpec, value: unknown): number | boolean {
  if (spec.type === 'bool') {
    if (typeof value !== 'boolean') throw new Error(`${spec.key} must be boolean`);
    return value;
  }
  if (typeof value !== 'number' || !Number.isFinite(value)) throw new Error(`${spec.key} must be finite`);
  if (spec.type === 'int' && !Number.isInteger(value)) throw new Error(`${spec.key} must be an integer`);
  if (value < spec.min || value > spec.max) throw new Error(`${spec.key} is outside ${spec.min}…${spec.max}`);
  return value;
}

export function normalizeParams(schema: ParamSchema, values: Record<string, unknown>): ParamValues {
  const specs = new Map(flattenSpecs(schema).map((spec) => [spec.key, spec]));
  const out = schemaDefaults(schema);
  const errors: string[] = [];
  for (const [key, value] of Object.entries(values)) {
    const spec = specs.get(key);
    if (!spec) {
      errors.push(`unknown parameter ${key}`);
      continue;
    }
    try {
      out[key] = validateParamValue(spec, value);
    } catch (error) {
      errors.push(error instanceof Error ? error.message : String(error));
    }
  }
  if (errors.length) throw new Error(errors.join('; '));
  return out;
}

export function paramsDifferFromDefaults(schema: ParamSchema, params: ParamValues): string[] {
  const defaults = schemaDefaults(schema);
  return Object.keys(params)
    .sort()
    .filter((key) => params[key] !== defaults[key]);
}
