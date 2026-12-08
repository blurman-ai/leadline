declare module '@leadline/visual-tokens' {
  export const tokens: {
    color: {
      light: Record<string, string>;
      depthRampDeep: ReadonlyArray<readonly [number, number, number, number]>;
    };
    confidence: { lowThreshold: number; hatchSpacingPx: number; hatchOpacity: number };
  };
  export function sampleDepthRamp(t: number): [number, number, number];
  export function depthColor01(depth: number, minDepth: number, maxDepth: number): [number, number, number];
  export function hexToRgb01(hex: string): [number, number, number];
  export function confidenceAt(surface: unknown, vertexIndex: number): number;
  export function confidenceHatchOpacity(confidence: number): number;
}
