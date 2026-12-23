import { directH265Player, getEncoderCodec } from '@/lib/encoder.ts';

import { H264Direct } from './h264-direct.tsx';
import { H265Mse } from './h265-mse.tsx';
import type { PlayerProps } from './players.ts';

// The device's stream over a WebSocket. The page has asked the browser about
// the codec before it mounts a player, so the answer is known here.
export const Direct = (props: PlayerProps) => {
  const player = directH265Player();
  return getEncoderCodec() === 'h265' && (player === 'hvc1' || player === 'hev1') ? (
    <H265Mse sampleEntry={player} {...props} />
  ) : (
    <H264Direct {...props} />
  );
};
