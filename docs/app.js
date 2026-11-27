import { SIZE, POINTS, BLACK, coordinate, winningLine } from "./rules.js";

const boardElement = document.querySelector("#board");
const columns = document.querySelector("#columns");
const rows = document.querySelector("#rows");
const status = document.querySelector("#status");
const turnDetail = document.querySelector("#turn-detail");
const lastMove = document.querySelector("#last-move");
const sides = [...document.querySelectorAll("input[name='side']")];
const colorName = player => player === BLACK ? "黑棋" : "白棋";
const board = new Int8Array(POINTS);
const cells = [];
const center = Math.floor(POINTS / 2);
const stars = new Set([48, 56, center, 168, 176]);
let worker;
let ready = false;
let round = 0;
let human = BLACK;
let turn = BLACK;
let count = 0;
let previous = -1;
let focusPoint = center;
let ended = false;
let failed = false;

function addLabel(container, text) {
  const label = document.createElement("span");
  label.textContent = text;
  container.append(label);
}
for (let i = 0; i < SIZE; i++) {
  addLabel(columns, String.fromCharCode(65 + i));
  addLabel(rows, i + 1);
}

function focusCell(index) {
  cells[focusPoint].tabIndex = -1;
  focusPoint = index;
  cells[index].tabIndex = 0;
}

function navigate(event, index) {
  const row = Math.floor(index / SIZE);
  const col = index % SIZE;
  let next;
  switch (event.key) {
    case "ArrowUp": next = Math.max(0, row - 1) * SIZE + col; break;
    case "ArrowDown": next = Math.min(SIZE - 1, row + 1) * SIZE + col; break;
    case "ArrowLeft": next = row * SIZE + Math.max(0, col - 1); break;
    case "ArrowRight": next = row * SIZE + Math.min(SIZE - 1, col + 1); break;
    default: return;
  }
  event.preventDefault();
  focusCell(next);
  cells[next].focus();
}

for (let index = 0; index < POINTS; index++) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = stars.has(index) ? "cell star" : "cell";
  button.tabIndex = index === center ? 0 : -1;
  button.addEventListener("click", () => {
    focusCell(index);
    if (ready && !ended && !failed && turn === human && board[index] === 0) place(index);
  });
  button.addEventListener("keydown", event => navigate(event, index));
  cells.push(button);
  boardElement.append(button);
}

function setStatus(title, detail, busy = false) {
  status.textContent = title;
  turnDetail.textContent = detail;
  boardElement.classList.toggle("awaiting-player", ready && !ended && !failed && turn === human);
  boardElement.setAttribute("aria-busy", String(busy));
}

function nextTurn() {
  if (!ready) {
    setStatus("正在载入 AlphaMeow", "模型在浏览器中运行。", true);
  } else if (turn === human) {
    setStatus("轮到你了", "你执" + colorName(human) + "。");
  } else {
    setStatus("AlphaMeow 正在思考", "阿法喵呜执" + colorName(turn) + "。", true);
    const snapshot = board.slice();
    worker.postMessage({ round, player: turn, board: snapshot.buffer }, [snapshot.buffer]);
  }
}

function place(index) {
  board[index] = turn;
  count++;
  if (previous !== -1) cells[previous].classList.remove("last");
  cells[index].classList.add(turn === BLACK ? "black" : "white", "last");
  cells[index].setAttribute("aria-label", coordinate(index) + "，" + colorName(turn));
  previous = index;
  lastMove.textContent = "第 " + count + " 手 · " + colorName(turn) + " " + coordinate(index);
  const line = winningLine(board, index);
  if (line.length || count === POINTS) {
    ended = true;
    for (const point of line) cells[point].classList.add("winning");
    setStatus(line.length ? (turn === human ? "你赢了" : "AlphaMeow 获胜") : "平局",
      line.length ? colorName(turn) + "连成 " + line.length + " 子。" : "棋盘已满。");
    return;
  }
  turn = -turn;
  nextTurn();
}

function showError(message) {
  if (!ready) {
    worker?.terminate();
    worker = undefined;
  }
  failed = true;
  setStatus("无法继续当前对局", message + "。可点击重新开局再试。");
}

function connect() {
  try {
    const workerUrl = new URL("./engine-worker.js", import.meta.url);
    workerUrl.search = new URL(import.meta.url).search;
    worker = new Worker(workerUrl, { type: "module" });
    worker.onmessage = ({ data }) => {
      if (data.type === "ready") {
        ready = true;
        nextTurn();
      } else if (data.type === "error" && (data.round === undefined || data.round === round)) {
        showError(data.message);
      } else if (data.type === "move" && data.round === round && !ended && !failed && turn !== human) {
        if (!Number.isInteger(data.move) || data.move < 0 || data.move >= POINTS || board[data.move]) {
          showError("模型返回了无效落点");
        } else {
          place(data.move);
        }
      }
    };
    worker.onerror = () => {
      ready = false;
      showError("浏览器无法运行搜索引擎");
    };
  } catch {
    showError("浏览器无法启动模型");
  }
}

function startGame() {
  round++;
  human = Number(sides.find(input => input.checked).value);
  turn = BLACK;
  count = 0;
  previous = -1;
  ended = false;
  failed = false;
  board.fill(0);
  for (const [index, button] of cells.entries()) {
    button.classList.remove("black", "white", "last", "winning");
    button.setAttribute("aria-label", coordinate(index) + "，空位");
  }
  focusCell(center);
  lastMove.textContent = "还没有落子";
  if (!worker) connect();
  if (!failed) nextTurn();
}

document.querySelector("#restart").addEventListener("click", startGame);
for (const input of sides) input.addEventListener("change", startGame);
startGame();
