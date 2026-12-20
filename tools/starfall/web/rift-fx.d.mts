export type Pack = 'combat' | 'elemental' | 'projectiles' | 'environment' | 'status' | 'rewards';
export type Effect =
  | 'slash' | 'impact' | 'critical' | 'block' | 'dodge' | 'heal' | 'miss'
  | 'inferno' | 'thunder' | 'glacier' | 'venom' | 'radiance' | 'eclipse' | 'tide' | 'rupture' | 'cyclone'
  | 'arrow' | 'fireball' | 'missile' | 'lance' | 'chain' | 'disc' | 'volley' | 'meteor' | 'blink'
  | 'rain' | 'storm' | 'snow' | 'fog' | 'wind' | 'waterfall' | 'fireflies' | 'petals' | 'aurora'
  | 'ward' | 'burning' | 'frozen' | 'stun' | 'bleed' | 'regen' | 'haste' | 'bind' | 'suspend'
  | 'level' | 'beacon' | 'rarity' | 'forge' | 'coins' | 'xp' | 'revive';
export type Layer = 'ground' | 'body' | 'front' | 'all';
export type Surface = 'none' | 'stone' | 'water' | 'meadow' | 'snow';
export type Palette = 'native' | 'jade' | 'rose' | 'solar' | 'electric' | 'violet'
  | readonly [number,number,number,number,number,number] | Uint32Array;
export interface Options {
  mirror?: boolean;
  palette?: Palette;
  surface?: Surface;
  /** Integer from 0 (off) to 255 (default). */
  intensity?: number;
  /** Integer art pixels relative to the target, each in [-192, 192]. */
  sourceX?: number;
  sourceY?: number;
  /** 1024 at full detail or 144 to 1023 for compact. Below 144 omits active effects. */
  marks?: number;
  particles?: number;
}
export type Visit = (x:number,y:number,width:number,height:number,rgb:number,alpha:number,light:boolean)=>void;
export interface Entry {
  readonly id: Effect;
  readonly index: number;
  readonly name: string;
  readonly pack: Pack;
  readonly impactMs: number;
  readonly decayMs: number;
  readonly endMs: number;
  readonly loop: boolean;
}
export interface FX {
  readonly effects: readonly Entry[];
  info(id: Effect): Entry;
  sample(id: Effect, ageMs: number, seed?: number, options?: Options): void;
  contact(id: Effect, elapsedMs: number, seed?: number, options?: Options): void;
  each(layer: Layer, visit: Visit): void;
  readonly count: number;
  readonly groundEnd: number;
  readonly bodyEnd: number;
  readonly particles: number;
  readonly dropped: number;
  readonly omitted: boolean;
  readonly light: number;
  readonly gust: number;
  readonly lift: number;
  readonly projectileX: number | null;
  readonly projectileY: number | null;
  /** Borrowed, read-only by convention. Use the first count * 12 bytes before resampling. */
  readonly bytes: Uint8Array;
  /** Same borrowed buffer, count * 3 little-endian words. */
  readonly words: Uint32Array;
}
export function loadFX(source?: URL | string | ArrayBuffer | Uint8Array): Promise<FX>;
