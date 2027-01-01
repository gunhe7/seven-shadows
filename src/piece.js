// 블렌더에서 깎은 말: 눌러 담은 도형(piece.bin)과 돋을새김 그림을 풀어 그래픽 카드에 올린다. 만드는 쪽은 tools/piece/build.py
import MESH_URL from './piece.bin?url';
import RELIEF_URL from './piece-relief.webp';

const STRIDE = 20; // 정점 하나의 바이트 수

/** 바이트 자리별로 모아 앞 값과의 차이로 적힌 것을 되돌린다 */
function unpack(raw) {
  const head = new DataView(raw);
  const all = new Uint8Array(raw);
  const levels = [];
  let at = 8;
  for (let k = 0; k < head.getUint32(4, true); k++) {
    const nv = head.getUint32(at, true);
    const ni = head.getUint32(at + 4, true);
    at += 8;
    const verts = new Uint8Array(nv * STRIDE);
    for (let b = 0; b < STRIDE; b++, at += nv) for (let i = 0, v = 0, o = b; i < nv; i++, o += STRIDE) verts[o] = v = (v + all[at + i]) & 255;
    const index = new Uint32Array(ni);
    for (let i = 0, v = 0; i < ni; i++) {
      const z = all[at + i] | (all[at + ni + i] << 8) | (all[at + 2 * ni + i] << 16) | (all[at + 3 * ni + i] << 24);
      index[i] = v += (z >>> 1) ^ -(z & 1);
    }
    at += ni * 4;
    levels.push({ verts, index });
  }
  return levels;
}

/** 내려받고 푼다 (그리기 도구가 준비되는 동안 미리 시작한다) */
export async function fetchPiece() {
  const get = async (url) => {
    const r = await fetch(url);
    if (!r.ok) throw new Error(`${r.status} ${url}`);
    return r;
  };
  const [raw, relief] = await Promise.all([
    get(MESH_URL).then((r) => new Response(r.body.pipeThrough(new DecompressionStream('deflate'))).arrayBuffer()),
    get(RELIEF_URL).then((r) => r.blob()).then((b) => createImageBitmap(b, { colorSpaceConversion: 'none', premultiplyAlpha: 'none' })),
  ]);
  return { levels: unpack(raw), relief };
}

/** 방 안의 석상이 쓰는 모양: 자리, 법선, 그림 자리, 재질, 가장자리, 그늘 (모두 실수) */
function statue({ verts }) {
  const view = new DataView(verts.buffer);
  const n = verts.length / STRIDE;
  const out = new Float32Array(n * 11);
  for (let i = 0; i < n; i++) {
    const o = i * STRIDE;
    const k = i * 11;
    for (let d = 0; d < 3; d++) out[k + d] = (view.getUint16(o + d * 2, true) / 65535) * 2.2 - 0.6;
    let x = view.getInt16(o + 6, true) / 32767;
    let y = view.getInt16(o + 8, true) / 32767;
    const z = 1 - Math.abs(x) - Math.abs(y);
    if (z < 0) [x, y] = [(1 - Math.abs(y)) * (x >= 0 ? 1 : -1), (1 - Math.abs(x)) * (y >= 0 ? 1 : -1)];
    const l = Math.hypot(x, y, z);
    out.set([x / l, y / l, z / l, 0, 0, verts[o + 16] === 19 ? 8 : verts[o + 16], 9, verts[o + 18] / 255], k + 3);
  }
  return out;
}

/** 엔진에 넘긴다. hall 이면 등불 위의 석상도 같은 모양으로 세운다 */
export function givePiece({ levels, relief }, { gl, put, x }, hall) {
  const buffer = (target, data) => {
    const b = gl.createBuffer();
    gl.bindBuffer(target, b);
    gl.bufferData(target, data, gl.STATIC_DRAW);
    return put(b);
  };
  gl.bindVertexArray(null);
  levels.forEach((l, i) => x.set_piece(i, buffer(gl.ARRAY_BUFFER, l.verts), buffer(gl.ELEMENT_ARRAY_BUFFER, l.index), l.index.length));
  if (hall) x.set_statue(buffer(gl.ARRAY_BUFFER, statue(levels[1])), buffer(gl.ELEMENT_ARRAY_BUFFER, levels[1].index), levels[1].index.length);
  const t = gl.createTexture();
  gl.activeTexture(gl.TEXTURE0);
  gl.bindTexture(gl.TEXTURE_2D, t);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.R8, gl.RED, gl.UNSIGNED_BYTE, relief);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
  x.set_relief(put(t), relief.width >> 1);
  gl.deleteTexture(t);
  relief.close();
}
