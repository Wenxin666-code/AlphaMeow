export async function createEngine(wasm, weights) {
  let memory;
  const { instance } = await WebAssembly.instantiate(wasm, {
    wasi_snapshot_preview1: {
      fd_close: () => 0,
      fd_seek: () => 8,
      fd_write(_fd, vectors, count, written) {
        if (!memory) return 8;
        const view = new DataView(memory.buffer);
        let size = 0;
        for (let i = 0; i < count; i++) size += view.getUint32(vectors + i * 8 + 4, true);
        view.setUint32(written, size, true);
        return 0;
      },
    },
  });
  const api = instance.exports;
  memory = api.memory;
  api._initialize();
  if (weights.byteLength !== 4 * api.alphameow_weights_count()) {
    throw new Error("模型权重长度不匹配");
  }
  new Uint8Array(memory.buffer, api.alphameow_weights(), weights.byteLength)
    .set(new Uint8Array(weights));
  return {
    play(board, player) {
      if (!(board instanceof Int8Array) || board.length !== 225 || ![1, -1].includes(player)) {
        throw new Error("无效的棋盘或执棋方");
      }
      new Int8Array(memory.buffer, api.alphameow_board(), 225).set(board);
      const move = api.alphameow_play(player);
      if (move < 0 || move >= 225 || board[move] !== 0) throw new Error("模型返回了无效落点");
      return move;
    },
    scores() {
      return new Float32Array(memory.buffer, api.alphameow_scores(), 225).slice();
    },
  };
}
