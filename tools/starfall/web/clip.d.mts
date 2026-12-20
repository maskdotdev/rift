import type { Effect, FX, Options } from './rift-fx.mjs';

export interface ClipOptions extends Options {
  /** Integral tick rate from 1 to 120, default 30. */
  fps?: number;
  seed?: number;
  /** Maximum bytes of copied mark data, exclusive of JS object overhead. */
  maxBytes?: number;
}
export type RecordedPose = Pick<FX,
  'count' | 'groundEnd' | 'bodyEnd' | 'particles' | 'dropped' | 'omitted' | 'words' |
  'light' | 'gust' | 'lift' | 'projectileX' | 'projectileY'
> & { readonly ageMs: number };
export interface Clip {
  readonly id: Effect;
  readonly loop: boolean;
  readonly fps: number;
  readonly endMs: number;
  readonly length: number;
  readonly bytes: number;
  /** Reuses the same pose each tick. Its mark words are read-only by convention. */
  at(ageMs: number): RecordedPose | null;
}
export function prepareClip(fx: FX, id: Effect, config?: ClipOptions): Generator<number, Clip>;
export function bakeClip(fx: FX, id: Effect, config?: ClipOptions): Clip;
