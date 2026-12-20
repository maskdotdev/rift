import type { FX, Layer } from './rift-fx.mjs';
export type Packet = Pick<FX, 'count' | 'words' | 'groundEnd' | 'bodyEnd' | 'omitted'>;
export interface Batch {
  begin(width?:number,height?:number): void;
  /** Integer origin (-8192 through 8191) and integer scale (1 through 16). */
  add(fx:Packet,x:number,y:number,scale?:number,layer?:Layer): void;
  /** Returns submitted mark count. Does not clear the framebuffer. */
  draw(): number;
  dispose(): void;
}
export function createBatch(gl:WebGL2RenderingContext,capacity?:number): Batch;
