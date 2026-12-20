// Optional adapter for a CPU painter with separate color and light surfaces.
// Use it when preparing reusable sprites. A quad renderer can use fx.each directly.
import type { CombatFX, Layer, Visit } from './rift-combat.mjs';

export interface PixelPainter {
  blend(x: number, y: number, rgb: number, alpha: number): void;
  bloom(x: number, y: number, radius: number, rgb: number, intensity: number, squash: number): void;
}

export function bindCombatPainter(fx: CombatFX, painter: PixelPainter) {
  const visit: Visit = (x, y, w, h, rgb, alpha, light) => {
    const a = alpha / 255;
    if (light) {
      painter.bloom(x + w / 2, y + h / 2, w / 2, rgb, a, h / w);
      return;
    }
    for (let row = y; row < y + h; ++row) {
      for (let col = x; col < x + w; ++col) painter.blend(col, row, rgb, a);
    }
  };
  return (layer: Layer = 'all') => fx.each(layer, visit);
}
