import { strict as assert } from "node:assert";
import { readFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { createEngine } from "../docs/engine-runtime.js";
import { BLACK, WHITE, SIZE, POINTS, winningLine } from "../docs/rules.js";

const file = path => readFileSync(new URL(path, import.meta.url));
const manifest = JSON.parse(file("../model/manifest.json"));
const weights = file("../docs/assets/policy.f32");
assert.equal(createHash("sha256").update(weights).digest("hex"), manifest.weights_sha256);
const engine = await createEngine(file("../docs/assets/alphameow.wasm"), weights);

const empty = new Int8Array(POINTS);
const first = engine.play(empty, BLACK);
assert.equal(first, 7 * SIZE + 7);
assert.equal(first, engine.play(empty, BLACK));
const reply = empty.slice();
reply[first] = BLACK;
assert.equal(reply[engine.play(reply, WHITE)], 0);

const mustWin = new Int8Array(POINTS);
for (let col = 4; col < 8; col++) mustWin[7 * SIZE + col] = BLACK;
mustWin[7 * SIZE + 3] = WHITE;
const finisher = engine.play(mustWin, BLACK);
assert.equal(finisher, 7 * SIZE + 8);
assert.equal(engine.play(mustWin, WHITE), finisher);
mustWin[finisher] = BLACK;
assert.equal(winningLine(mustWin, finisher).length, 5);
mustWin[7 * SIZE + 9] = BLACK;
assert.equal(winningLine(mustWin, finisher).length, 6);
console.log("AlphaMeow: verified model digest, center opening, deterministic legal moves, immediate win/defense and overline.");
