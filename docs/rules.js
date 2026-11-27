export const SIZE = 15;
export const POINTS = SIZE * SIZE;
export const BLACK = 1;
export const WHITE = -1;
const DIRECTIONS = [[1, 0], [0, 1], [1, 1], [-1, 1]];

export function coordinate(point) {
  return String.fromCharCode(65 + point % SIZE) + (Math.floor(point / SIZE) + 1);
}

export function winningLine(board, point) {
  const color = board[point];
  if (!color) return [];
  const x = point % SIZE;
  const y = Math.floor(point / SIZE);
  for (const [dx, dy] of DIRECTIONS) {
    const line = [point];
    for (const sign of [-1, 1]) {
      for (let step = 1; ; step++) {
        const col = x + sign * step * dx;
        const row = y + sign * step * dy;
        if (col < 0 || col >= SIZE || row < 0 || row >= SIZE ||
            board[row * SIZE + col] !== color) break;
        line.push(row * SIZE + col);
      }
    }
    if (line.length >= 5) return line;
  }
  return [];
}
