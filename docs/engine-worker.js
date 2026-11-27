import { createEngine } from "./engine-runtime.js";

async function readAsset(name) {
  const assetUrl = new URL(name, import.meta.url);
  assetUrl.search = new URL(import.meta.url).search;
  const response = await fetch(assetUrl);
  if (!response.ok) throw new Error("无法加载 " + name);
  return response.arrayBuffer();
}

const engine = Promise.all([readAsset("./assets/alphameow.wasm"), readAsset("./assets/policy.f32")])
  .then(([wasm, weights]) => createEngine(wasm, weights));

engine.then(() => self.postMessage({ type: "ready" }),
  error => self.postMessage({ type: "error", message: error.message }));

self.onmessage = async ({ data }) => {
  const { round, board, player } = data;
  try {
    const move = (await engine).play(new Int8Array(board), player);
    self.postMessage({ type: "move", round, move });
  } catch (error) {
    self.postMessage({ type: "error", round, message: error.message });
  }
};
