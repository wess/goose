const sprite = [
  "                 dddddd    ",
  "                dwwwwwwd   ",
  "               dwwwwwwwd   ",
  "               dwkdwwwwd   ",
  "               dwwwwwwwdoo ",
  "               dwwwwwwwdooo",
  "               dwwwwwwddoo ",
  "               dwwwwwd     ",
  "               dwwwwwd     ",
  " d            dwwwwwwd     ",
  "ddddd        ddwwwwwwd     ",
  "dwwwwdd    dddwwwwwwd      ",
  " dwwwwwddddwwwwwwwwd       ",
  "  dwwwwwwwwwwwwwwwd        ",
  "  dwwwwwwwwwwwwswwd        ",
  "   dwwwwwwwwwwsswd         ",
  "   dwwwwwwwssswwwd         ",
  "    dyyywwwswwwyd          ",
  "     dyyyysyyyd            ",
  "      dddbdddd             ",
  "        dbbbd              ",
  "         ddd               ",
];
const spriteColors = {
  d: "#2a1b2b", w: "#fff1ca", y: "#e8c59b", k: "#25152a",
  o: "#f9974d", s: "#ba5740", b: "#aa472f",
};

function drawGoose(ctx, x, y, { scale = 2, face = 1, step = 0 } = {}) {
  ctx.save();
  ctx.translate(x, y);
  ctx.scale(scale * face, scale);
  for (const [row, pixels] of sprite.entries()) {
    for (const [column, pixel] of [...pixels].entries()) {
      if (pixel === " ") continue;
      ctx.fillStyle = spriteColors[pixel];
      ctx.fillRect(column - 13, row - 24, 1, 1);
    }
  }
  ctx.fillStyle = "#e67e42";
  ctx.fillRect(-5, -4, 2, step ? 2 : 4);
  ctx.fillRect(-7 + step * 2, -1 - step, 5, 2);
  ctx.fillRect(1, -4, 2, step ? 4 : 2);
  ctx.fillRect(1 + step, -2 + step, 5, 2);
  ctx.restore();
}

const canvas = document.querySelector("#trail");
if (canvas) {
  const ctx = canvas.getContext("2d");
  const backdrop = document.createElement("canvas");
  backdrop.width = canvas.width;
  backdrop.height = canvas.height;
  const layer = backdrop.getContext("2d");
  const controls = document.querySelector(".controls");
  const pause = document.querySelector("[data-motion]");
  const honk = document.querySelector("[data-honk]");
  const motionPreference = matchMedia("(prefers-reduced-motion: reduce)");

  function rect(target, color, x, y, width, height) {
    target.fillStyle = color;
    target.fillRect(Math.floor(x), Math.floor(y), width, height);
  }

  function terrain(color, peaks, base = 180) {
    layer.fillStyle = color;
    for (let i = 1; i < peaks.length; i++) {
      const [left, top] = peaks[i - 1];
      const [right, bottom] = peaks[i];
      for (let x = left; x < right; x += 3) {
        const y = Math.round((top + (bottom - top) * (x - left) / (right - left)) / 2) * 2;
        layer.fillRect(x, y, Math.min(3, right - x), base - y);
      }
    }
  }

  function palm(x, y, size, shade, trunk) {
    const crown = y - size;
    for (let row = 0; row < size; row += 3) {
      rect(layer, trunk, x + Math.floor(row / 16), crown + row, 4 + Math.floor(row / 18), 3);
    }
    for (let column = -size * .54; column <= size * .58; column += 3) {
      const d = column / size;
      rect(layer, shade, x + column, crown - 8 + Math.floor(d * d * size * 1.9), 3, 4 + 8 * (1 - Math.abs(d)));
      rect(layer, shade, x + column, crown + 4 + Math.floor(d * d * size * 2.4), 3, 5);
    }
    rect(layer, shade, x - 2, crown - 15, 7, 20);
    rect(layer, shade, x - 5, crown - 10, 11, 12);
  }

  rect(layer, "#d88767", 0, 0, 384, 216);
  rect(layer, "#e69d73", 0, 38, 384, 120);
  rect(layer, "#efb47d", 0, 79, 384, 100);
  rect(layer, "#f2c084", 0, 108, 384, 50);

  for (let dy = -42; dy <= 42; dy += 2) {
    const half = Math.round(Math.sqrt(42 * 42 - dy * dy) / 2) * 2;
    const color = dy < 17 ? "#ffe2a0" : dy % 8 < 4 ? "#f8c57d" : "#ffda8e";
    rect(layer, color, 253 - half, 83 + dy, half * 2, 2);
  }
  for (const [x, y, width] of [[38, 46, 87], [59, 50, 40], [167, 30, 37], [183, 33, 25], [296, 66, 75], [275, 72, 63], [20, 85, 35]]) {
    rect(layer, "#f4b58b", x, y, width, 2);
  }

  terrain("#a45f66", [[0, 110], [30, 91], [56, 114], [72, 102], [99, 125], [142, 87], [173, 111], [188, 106], [219, 137], [263, 118], [283, 97], [308, 119], [330, 105], [351, 123], [384, 106]]);
  terrain("#79616a", [[0, 136], [30, 114], [51, 122], [77, 111], [104, 134], [130, 129], [148, 141], [170, 122], [192, 143], [230, 132], [271, 141], [315, 121], [345, 140], [384, 112]]);
  terrain("#5e6a60", [[0, 143], [33, 150], [56, 141], [83, 149], [112, 128], [140, 145], [168, 152], [209, 140], [247, 151], [284, 137], [311, 150], [337, 134], [384, 148]]);

  for (const [x, y, size] of [[16, 161, 46], [63, 165, 34], [84, 164, 26], [132, 168, 28], [208, 162, 26], [282, 169, 39], [314, 165, 49], [363, 164, 39]]) {
    palm(x, y, size, "#516752", "#615447");
  }
  for (let x = 0; x < 384; x += 4) {
    const height = 4 + (x * 23 % 9);
    rect(layer, x % 3 ? "#3d5848" : "#66804e", x, 171 - height, 4, height);
  }

  rect(layer, "#394c42", 0, 168, 384, 48);
  rect(layer, "#748756", 0, 168, 384, 4);
  rect(layer, "#a1a45e", 0, 168, 384, 2);
  rect(layer, "#32353b", 0, 178, 384, 38);
  rect(layer, "#3d625e", 129, 201, 255, 15);
  rect(layer, "#4a7970", 173, 198, 211, 18);
  rect(layer, "#6a9a7f", 208, 198, 118, 2);
  for (let x = 17; x < 384; x += 9) {
    const y = 177 + (x * 7 % 16);
    if (x < 160 || y < 192) {
      rect(layer, x % 4 ? "#57534b" : "#777152", x, y, 3 + x % 9, 2);
    }
  }
  for (const [x, y, width] of [[226, 204, 36], [297, 202, 31], [164, 208, 28], [331, 211, 42], [210, 212, 49], [283, 215, 39]]) {
    rect(layer, "#78a58a", x, y, width, 1);
  }

  palm(17, 170, 107, "#283c37", "#3d3b3a");
  palm(355, 172, 117, "#263831", "#393331");
  palm(376, 167, 74, "#334a37", "#393331");

  for (const [x, y, size] of [[0, 197, 17], [23, 200, 12], [64, 190, 12], [89, 211, 15], [367, 195, 19], [345, 211, 14], [319, 214, 9]]) {
    rect(layer, "#263b34", x, y - size, 3, size);
    rect(layer, "#527653", x - 4, y - size + 3, 10, 4);
    rect(layer, "#344b38", x - 7, y - size + 8, 13, 4);
  }

  rect(layer, "#241b2a", 304, 148, 24, 20);
  rect(layer, "#9f593b", 306, 150, 20, 16);
  rect(layer, "#e0a65f", 306, 150, 20, 3);
  rect(layer, "#6a483c", 307, 159, 18, 2);
  rect(layer, "#ffcc77", 314, 156, 4, 5);
  rect(layer, "#2a3435", 65, 157, 2, 12);
  rect(layer, "#b47850", 57, 153, 18, 7);
  rect(layer, "#e0aa66", 58, 153, 16, 2);

  let playing = !motionPreference.matches;
  let visible = true;
  let frame = 0;
  let last = 0;
  let honkStart = -Infinity;

  function paint(time) {
    ctx.drawImage(backdrop, 0, 0);
    const cycle = (time / 1000 + 2) % 15;
    const walk = Math.min(1, cycle / 6, (15 - cycle) / 6);
    const x = Math.round(85 + walk * 204);
    const face = cycle < 7.5 ? 1 : -1;
    const age = time - honkStart;
    const hop = age < 420 ? Math.round(Math.sin(age / 420 * Math.PI) * 13) : 0;
    rect(ctx, "#4f5945", x - 18, 169, 38, 3);
    drawGoose(ctx, x, 168 - hop, { face, step: Number(playing && Math.floor(time / 170) % 2) });
    if (age < 1000) {
      rect(ctx, "#2a1b2b", x + 10 * face - 21, 92, 42, 19);
      rect(ctx, "#fff1ca", x + 10 * face - 19, 94, 38, 15);
      rect(ctx, "#fff1ca", x + 10 * face - 5, 109, 4, 4);
      ctx.fillStyle = "#7e372d";
      ctx.font = "bold 9px monospace";
      ctx.textAlign = "center";
      ctx.fillText("HONK!", x + 10 * face, 104);
    }
    const spark = Math.floor(time / 310) % 4;
    rect(ctx, "#ffd385", 324 + spark * 3, 139 - spark, 2, 2);
    rect(ctx, "#ffda96", 49 - spark * 3, 129 + spark, 2, 1);
  }

  let scheduled = false;
  function tick(now) {
    scheduled = false;
    if (last) frame += Math.min(now - last, 50);
    last = now;
    paint(frame);
    if ((playing && visible) || frame - honkStart < 1000) queue();
    else last = 0;
  }

  function queue() {
    if (!scheduled) {
      scheduled = true;
      requestAnimationFrame(tick);
    }
  }

  function setPlaying(value) {
    playing = value;
    pause.textContent = playing ? "Pause" : "Play";
    pause.setAttribute("aria-pressed", String(!playing));
    if (playing && visible) queue();
  }

  pause.addEventListener("click", () => setPlaying(!playing));
  honk.addEventListener("click", () => {
    honkStart = frame;
    queue();
  });
  motionPreference.addEventListener("change", (event) => setPlaying(!event.matches));
  new IntersectionObserver(([entry]) => {
    visible = entry.isIntersecting;
    if (visible && playing) queue();
  }).observe(canvas);
  controls.hidden = false;
  paint(0);
  setPlaying(playing);
}
