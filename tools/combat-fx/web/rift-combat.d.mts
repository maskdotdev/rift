export type Move = 'slash' | 'impact' | 'critical' | 'block' | 'dodge' | 'heal' | 'miss';
export type Layer = 'ground' | 'body' | 'front' | 'all';
export interface Options {
  mirror?: boolean;
  palette?: 'native' | 'jade' | 'rose' | 'solar' | 'electric' | 'violet';
  /** 320 for full detail, 56 to 319 for compact. Smaller caps omit active effects. */
  marks?: number;
  particles?: number;
}
export type Visit = (x: number, y: number, width: number, height: number,
  rgb: number, alpha: number, light: boolean) => void;
export interface CombatFX {
  /** Start at the beginning of the wind-up, time in game milliseconds. */
  sample(move: Move, ageMs: number, seed?: number, options?: Options): void;
  /** Start at a confirmed contact. Never adds a wind-up delay. */
  contact(move: Move, elapsedMs: number, seed?: number, options?: Options): void;
  /** Keep this pose and redraw the foreground with another target's seed. */
  variant(seed: number): void;
  timing(move: Move): Readonly<{impactMs:number; decayMs:number; endMs:number}>;
  each(layer: Layer, visit: Visit): void;
  readonly count: number;
  readonly particles: number;
  readonly dropped: number;
  readonly omitted: boolean;
}
export function loadCombatFX(source?: URL | string | ArrayBuffer | Uint8Array): Promise<CombatFX>;
