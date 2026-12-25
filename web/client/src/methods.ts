// The first one is the product surface (`leadline densify` without --method); the others are there to compare with.
export const surfaceMethods = ['tension', 'canonical', 'naive', 'strip'] as const;

export const defaultMethod: string = surfaceMethods[0];

// A shared link names the method it was made with and keeps it; only a link without one gets the default.
export function methodFromLink(shared: string | undefined): string {
  return shared || defaultMethod;
}
