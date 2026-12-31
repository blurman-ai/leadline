import { LayerExtension, type Accessor, type Layer } from '@deck.gl/core';
import { hexToRgb01, supportColorGlsl, tokens } from '@leadline/visual-tokens';

/** What the support of a polygon layer sets: the colour of the confidence map, or how opaque the own colour is. */
export type SupportUse = 'colour' | 'opacity' | 'hatch only';

export interface SupportExtensionProps<DataT> {
  /** The support at every vertex of the closed clockwise polygon; `noSupport` at all of them leaves the colour alone. */
  getSupport?: Accessor<DataT, number[]>;
  /** How strongly the polygon is hatched, 0 to 1. */
  getHatch?: Accessor<DataT, number>;
}

export const noSupport = -1;

const varying = (direction: 'in' | 'out') => `${direction} float supportHere;\n${direction} float hatchHere;\n`;

// The support is interpolated and the colour made from it at the pixel. Of two triangles with a common edge both give
// it the same colours, so the map has no step anywhere, and a colour always means what the legend says.
const apply: Record<SupportUse, string> = {
  colour: 'color.rgb = leadlineSupportColor(supportHere);',
  opacity: 'color.a *= mix(70.0, 235.0, supportHere) / 255.0;',
  'hatch only': '',
};

// Lines at a fixed distance on the screen. Lines drawn in each triangle merge into a dark patch where the triangles are
// small, and that patch ends at the class like a border.
const hatchGlsl = `vec3 leadlineHatch(vec3 color, float strength) {
  float spacing = ${tokens.confidence.hatchSpacingPx.toFixed(1)};
  float phase = fract((gl_FragCoord.x + gl_FragCoord.y) / spacing);
  float line = 1.0 - smoothstep(0.45, 0.95, min(phase, 1.0 - phase) * spacing);
  return mix(color, vec3(${hexToRgb01(tokens.color.light.hatch!).map((v) => v.toFixed(6)).join(', ')}), line * strength);
}
`;

export class SupportExtension extends LayerExtension<{ use: SupportUse }> {
  static override extensionName = 'SupportExtension';
  static override defaultProps = {
    getSupport: { type: 'accessor', value: noSupport },
    getHatch: { type: 'accessor', value: 0 },
  };

  override getShaders(this: Layer, extension: this): unknown {
    return {
      modules: [
        {
          name: `support-${extension.opts.use.replace(' ', '-')}`,
          vs: `in float supports;\nin float hatches;\n${varying('out')}`,
          fs: `${varying('in')}${supportColorGlsl()}${hatchGlsl}`,
          inject: {
            'vs:#main-end': 'supportHere = supports; hatchHere = hatches;',
            'fs:DECKGL_FILTER_COLOR': `if (supportHere >= 0.0) { ${apply[extension.opts.use]} }
              color.rgb = leadlineHatch(color.rgb, hatchHere);`,
          },
        },
      ],
    };
  }

  override initializeState(this: Layer): void {
    this.getAttributeManager()?.add({
      supports: { size: 1, type: 'float32', stepMode: 'dynamic', accessor: 'getSupport' },
      hatches: { size: 1, type: 'float32', stepMode: 'dynamic', accessor: 'getHatch' },
    });
  }
}
