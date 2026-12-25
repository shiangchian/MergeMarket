const Art = (() => {
  const LINE = "#2b2130";
  const p = (d, fill = "none", extra = "") => `<path d="${d}" fill="${fill}" ${extra}/>`;
  const c = (x, y, r, fill, extra = "") => `<circle cx="${x}" cy="${y}" r="${r}" fill="${fill}" ${extra}/>`;
  const e = (x, y, rx, ry, fill, extra = "") => `<ellipse cx="${x}" cy="${y}" rx="${rx}" ry="${ry}" fill="${fill}" ${extra}/>`;
  const r = (x, y, w, h, fill, rx = 0, extra = "") => `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${rx}" fill="${fill}" ${extra}/>`;
  const FLAT = 'stroke="none"';
  const steam = "M18 14c-3-3 3-5 0-9M26 14c-3-3 3-5 0-9";
  const bowl = (fill, y = 25) => p(`M6 ${y}h36c0 10-7 16-18 16S6 ${y + 10} 6 ${y}z`, fill);
  const stand = (color, sign) => r(11, 16, 26, 26, "#fff3dc", 0) + r(7, 31, 34, 12, color, 2) + `<g transform="translate(16 17) scale(.33)">${sign}</g>`
    + p("M4 17L9 5h30l5 12z", "#fff") + p("M4 17L9 5h6l-3 12zM20 17l1-12h6l1 12zM36 17L33 5h6l5 12z", color, FLAT) + p("M4 17L9 5h30l5 12z")
    + p("M4 17c0 5 8 5 8 0 0 5 8 5 8 0 0 5 8 5 8 0 0 5 8 5 8 0 0 5 8 5 8 0z", "#fff");

  const art = {
    1: p("M9 39C6 20 19 8 40 8c1 20-9 33-31 31z", "#4fa35a") + p("M6 43L30 18M17 31l-1-9M23 25l10 1"),
    2: p("M24 13C23 4 36 3 36 11") + r(31, 11, 11, 9, "#d8412f", 1) + p("M12 20l5-6h14l5 6v22H12z", "#f6e7c8") + r(16, 25, 16, 13, "#a8683a", 2, FLAT),
    3: p(steam) + p("M34 24c9-1 9 10-1 10") + p("M8 21h27v8c0 8-5 13-13.500 13S8 37 8 29z", "#fff") + e(21.5, 21, 13.500, 4, "#c9772e"),
    4: p("M12 23c-10-1-9 14 1 14") + p("M35 28c5-1 5-7 9-8l-1 4c-2 5-4 10-9 11z", "#d4573c") + e(24, 30, 14, 11.500, "#d4573c") + p("M14 22c2-8 18-8 20 0z", "#b94530") + c(24, 13.500, 2.500, "#f6c453"),
    5: p("M27 12l5-10", "none", 'stroke="#2f6db3" stroke-width="4"') + p("M12 12h24l-3 31H15z", "#e2b684") + p("M12 12h24l-.8 9c-4 3-6-2-10 0s-7 2-12.400 0z", "#fff4e0"),
    6: p("M25 12l4-10", "none", 'stroke="#d8412f" stroke-width="5"') + p("M12 17h24l-3 26H15z", "#d99a5b") + p("M12 17C12 5 36 5 36 17z", "#cdeaf3") + r(10, 15.500, 28, 4, "#fff", 2) + [[18.500, 38], [24, 38.500], [29.500, 38], [21, 32.500], [27, 32.500]].map(q => c(q[0], q[1], 2.700, "#3a2320", FLAT)).join(""),
    8: p("M25 7c12 9 13 24-1 34C10 31 12 16 25 7z", "#b98150") + p("M24 14c-5 6-5 13-2 19", "none", 'stroke="#e6bd90"'),
    9: p("M24 36V20") + p("M24 24c-3-10-11-12-17-11 1 10 8 14 17 11z", "#5fb35f") + p("M24 20C25 10 33 7 41 8c0 9-7 14-17 12z", "#7cc66d") + p("M7 42c5-9 29-9 34 0z", "#8a5a33"),
    10: p("M24 27v16") + p("M24 38c-3-6-8-7-13-6 1 6 6 9 13 6z", "#5fb35f") + [[24, 9.500], [33, 16], [29.500, 26], [18.500, 26], [15, 16]].map(q => c(q[0], q[1], 6.200, "#f08ab0")).join("") + c(24, 18.500, 5, "#f7c948"),
    11: p("M33 12c1-4 4-7 8-7") + p("M33 12c-6-4-12-3-15-7 7-3 13 0 15 7z", "#5fb35f") + p("M33 12c12 9 6 31-11 31C8 43 4 30 13 22c6-6 12-4 20-10z", "#f8b02c") + p("M12 27c-3 6 0 13 8 14-3-5-3-9-8-14z", "#ec6a35", FLAT),
    12: p("M20 13l-4-11", "none", 'stroke="#1f8a5b" stroke-width="4"') + p("M11 13h24l-3 30H14z", "#fff") + p("M12 19h22l-2.300 24H14.300z", "#f9a72b") + c(35, 13, 8, "#ffd56b") + c(35, 13, 5, "#f8b02c", FLAT) + p("M35 8v10M30 13h10", "none", 'stroke="#ffd56b" stroke-width="1.500"'),
    13: p("M9 28C8 10 40 10 39 28z", "#f3fbff") + p("M13 20C17 8 31 8 35 20c-3 4-5 0-8 3s-5-2-7 0-5 1-7-3z", "#f8b02c") + c(24, 9, 3.500, "#d8412f") + bowl("#4db2cf", 28),
    15: e(15, 27, 5, 9, "#fff", 'transform="rotate(28 15 27)"') + e(33, 28, 5, 9, "#fff", 'transform="rotate(-24 33 28)"') + e(25, 17, 5, 9, "#fff", 'transform="rotate(-62 25 17)"') + e(24, 36, 5, 8, "#fff", 'transform="rotate(84 24 36)"'),
    16: p("M9 26C9 10 39 10 39 26z", "#fff") + p("M17 19l2-2M25 16l3 1M31 21l2 1", "none", 'stroke="#c9c2b8"') + bowl("#2f6db3") + p("M9 32c8 3 22 3 30 0", "none", 'stroke="#fff"'),
    17: p("M24 7c5 0 18 23 17 29-1 7-33 7-34 0C6 30 19 7 24 7z", "#fff") + p("M17 28h14v13H17z", "#27392f"),
    18: p("M8 20v14c0 8 32 8 32 0V20z", "#27392f") + e(24, 20, 16, 8.500, "#fff") + e(24, 20, 7.500, 4, "#ef7a5a") + p("M24 16v8", "none", 'stroke="#f7c948" stroke-width="3"'),
    19: e(24, 36, 20, 7, "#dfe9ef") + p("M9 34c1-20 29-20 30 0-6 5-24 5-30 0z", "#f5c65a") + [[17, 28, "#1f8a5b"], [25, 23, "#ef7a5a"], [31, 29, "#1f8a5b"], [22, 32, "#ef7a5a"], [28, 34, "#fff"], [19, 22, "#fff"]].map(q => r(q[0], q[1], 4, 4, q[2], 1, FLAT)).join(""),
    20: r(5, 11, 38, 31, "#c8402f", 5) + r(9.500, 15.500, 14, 22, "#fff", 2) + c(16.500, 26.500, 3, "#d8412f", FLAT) + r(26.500, 15.500, 12, 10, "#f5c65a", 2) + r(26.500, 28, 12, 9.500, "#4fa35a", 2),
    22: p("M19 38h10l2 5H17z", "#e59a80") + p("M24 40C13 37 5 28 7 20 10 6 38 6 41 20c2 8-6 17-17 20z", "#f6bda8") + p("M24 39V11M22 39L14 14M26 39l8-25M20 38L8 22M28 38l12-16"),
    23: p("M35 13c4-3 6-6 6-10M33 12c1-4 1-6-1-9") + p("M29 37l10 5-1-12z", "#f7a988") + p("M37 14C20 6 7 17 10 30c2 9 13 13 21 9l-2-8c-6 2-10-3-8-8s8-5 14-4c3 0 4-3 2-5z", "#f0835f") + p("M15 17l7 5M10 27l10-1M16 38l6-7") + c(32, 14.500, 1.500, LINE, FLAT),
    24: p("M12 32l-7 3M13 36l-5 5M36 32l7 3M35 36l5 5") + p("M14 24C5 23 3 13 8 7c1 4 4 5 7 3 2 6 2 10-1 14zM34 24c9-1 11-11 6-17-1 4-4 5-7 3-2 6-2 10 1 14z", "#e8583d") + e(24, 30, 13, 10, "#e2482f") + p("M20 21v-5M28 21v-5") + c(20, 15, 2.500, "#fff") + c(28, 15, 2.500, "#fff") + p("M20 33c2 2 6 2 8 0"),
    25: p("M33 25l11-10-2 10 2 10z", "#3f8cc4") + p("M4 26C11 11 28 11 36 25 28 40 11 40 4 26z", "#62aede") + p("M17 16c4 6 4 13 0 20") + c(11, 23, 2, LINE, FLAT) + p("M23 22l3 3-3 3M29 22l3 3-3 3", "none", 'stroke="#3f8cc4"'),
    26: p("M16 30c-2 6-6 6-8 12M21 31c0 6-3 8-3 13M27 31c0 6 3 8 3 13M32 30c2 6 6 6 8 12", "none", 'stroke="#c96f8a" stroke-width="4"') + p("M24 3L10 17l5 1c-1 5-1 11 1 14h16c2-3 2-9 1-14l5-1z", "#eda3b7") + c(20, 26, 2, LINE, FLAT) + c(28, 26, 2, LINE, FLAT),
    27: e(24, 32, 21, 10, "#dfe9ef") + p("M8 30c-2-9 8-9 11-13 5-5 13-1 14 3 7 0 9 7 5 11-6 7-26 6-30-1z", "#f8d25c") + p("M13 27c4 4 6-2 11 1s8-3 12 1c-2 6-20 7-23-2z", "#d4512f", FLAT) + c(20, 22, 3, "#9aa8a4") + c(29, 23, 3, "#9aa8a4") + p("M24 18c3-1 5-4 4-7-4 0-6 3-4 7z", "#5fb35f"),
    29: p("M24 45V15") + [[17, 34], [17, 26], [17, 18]].map(q => e(q[0], q[1], 4, 6, "#ecb740", `transform="rotate(-32 ${q[0]} ${q[1]})"`)).join("") + [[31, 34], [31, 26], [31, 18]].map(q => e(q[0], q[1], 4, 6, "#ecb740", `transform="rotate(32 ${q[0]} ${q[1]})"`)).join("") + e(24, 10, 4, 7, "#ecb740"),
    30: p("M14 15C7 22 4 42 11 43h26c7-1 4-21-3-28z", "#f7eedb") + p("M10 6h28l-4 9H14z", "#f7eedb") + p("M13 15h22", "none", 'stroke="#d8412f" stroke-width="4"') + e(24, 30, 8, 6, "#ecb740") + p("M24 26v8"),
    31: p("M6 35C4 22 13 13 24 14c12 0 20 10 18 21-3 8-33 8-36 0z", "#f3d6a2") + p("M15 24c4-4 9-5 14-3M31 29c3 0 5-1 6-3", "none", 'stroke="#c99a58"'),
    32: p("M29 24L42 3M25 24L35 2", "none", 'stroke="#8a5a33" stroke-width="3"') + p("M9 24c0-8 5-4 6-9s6-2 8 0 7-3 9 1 7 1 7 8z", "#f8dc84") + p("M14 24c0-5 4-3 5-6M22 24c0-4 4-3 5-6M30 24c0-3 2-3 3-5", "none", 'stroke="#d2a53c"') + bowl("#d8412f", 24) + p("M10 31c8 4 20 4 28 0", "none", 'stroke="#fff"'),
    33: p("M16 25C17 14 28 9 33 9c6 0 12 6 12 16-6 4-23 5-29 0z", "#f3e3bf") + p("M3 38c1-13 13-20 19-20s15 6 16 20c-7 5-28 5-35 0z", "#fbf1d8") + p("M10 27l5 6M16 22l3 8M23 20l1 9M30 24l-2 7"),
    34: r(9, 38, 30, 5, "#e8dcc4", 2) + p("M6 36C3 20 14 9 24 9s21 11 18 27c-5 5-31 5-36 0z", "#fffaf0") + p("M24 10c0 6-5 9-10 10M24 10c-1 6 1 10 2 13M24 10c1 5 6 8 11 8") + c(24, 10, 2, "#fffaf0"),
    36: r(12, 15, 24, 28, "#fff", 4) + p("M12 27h24v12c0 2-2 4-4 4H16c-2 0-4-2-4-4z", "#d8412f") + r(11, 6, 26, 9, "#8a5a33", 3) + p("M24 21l2.600 5.300 5.800.800-4.200 4.100 1 5.800-5.200-2.700-5.200 2.700 1-5.800-4.200-4.100 5.800-.800z", "#f7c948"),
    37: p("M7 31L33 5c8 5 7 13-1 21L18 40z", "#e3ebf0") + p("M12 31L31 11", "none", 'stroke="#fff"') + p("M20 38l-8 7c-6 0-9-4-9-8l7-9z", "#8a5a33")
  };
  art[7] = stand("#1f8a5b", art[3]);
  art[14] = stand("#f08a24", art[11]);
  art[21] = stand("#2f6db3", art[17]);
  art[28] = stand("#1b8a94", art[25]);
  art[35] = stand("#d8412f", art[32]);

  const wrap = (inner, name = "") => `<svg viewBox="0 0 48 48" ${name ? `role="img" aria-label="${name}"` : 'aria-hidden="true"'}><g stroke="${LINE}" stroke-width="2" stroke-linejoin="round" stroke-linecap="round" fill="none">${inner}</g></svg>`;
  const item = (id, name) => wrap(art[id] || "", name);
  const crate = (first, second) => wrap(r(3, 8, 42, 37, "#d9a35c", 3) + p("M3 17h42M3 36h42", "none", 'stroke="#9c6a30"') + r(9, 12, 30, 28, "#fff8ea", 3) + `<g transform="translate(12 14) scale(.5)">${art[first]}</g>` + (second ? c(38, 10, 9.500, "#fff8ea") + `<g transform="translate(31.500 3.500) scale(.27)" stroke-width="3">${art[second]}</g>` : ""));
  const lid = () => `<svg viewBox="0 0 48 48" aria-hidden="true"><rect x="1" y="1" width="46" height="46" rx="5" fill="#d3a062" fill-opacity=".42"/><path d="M2 14L14 2M34 2l12 12M46 34L34 46M14 46L2 34" stroke="#8a5a2b" stroke-width="5"/><rect x="2" y="2" width="44" height="44" rx="4" fill="none" stroke="#8a5a2b" stroke-width="4"/></svg>`;

  const SKIN = ["#f6d3b0", "#e8b88d", "#c98f62", "#fbe0c4"], HAIR = ["#2b2130", "#6a3f24", "#b9b4b0", "#8c4a2f"], TOP = ["#d8412f", "#2f6db3", "#1f8a5b", "#f08a24", "#7a4fa0"];
  function face(n) {
    const skin = SKIN[n % 4], hair = HAIR[(n >> 1) % 4], top = TOP[n % 5], kind = n % 6;
    const back = { 0: p("M9 34C5 8 43 8 39 34z", hair), 1: c(24, 7, 6, hair) + p("M11 24C9 6 39 6 37 24z", hair), 2: p("M11 24C9 6 39 6 37 24z", hair), 3: p("M11 24C9 6 39 6 37 24z", hair), 4: c(9, 24, 5, hair) + c(39, 24, 5, hair) + p("M11 24C9 6 39 6 37 24z", hair), 5: "" }[kind];
    const front = { 0: p("M12 22c5-1 10-4 13-9 2 5 6 8 11 9C36 6 12 6 12 22z", hair), 1: p("M12 20c8-1 15-4 17-8 2 4 4 6 7 8C36 6 12 6 12 20z", hair), 2: p("M8 17h32M12 17C12 3 36 3 36 17z", top), 3: p("M12 20c3-8 21-8 24 0C36 6 12 6 12 20z", hair), 4: p("M12 21c8 0 12-4 12-8 0 4 4 8 12 8C36 6 12 6 12 21z", hair), 5: p("M13 19c2-3 3-4 5-5M35 19c-2-3-3-4-5-5", "none", `stroke="${hair}" stroke-width="3"`) }[kind];
    const extra = n % 4 === 1 ? c(18.500, 25, 4, "none") + c(29.500, 25, 4, "none") + p("M22.500 25h3") : "";
    return wrap(back + p("M7 48c0-9 7-11 17-11s17 2 17 11z", top) + e(24, 25, 12, 13, skin) + front + c(19, 25, 1.600, LINE, FLAT) + c(29, 25, 1.600, LINE, FLAT) + extra + p(n % 3 ? "M20 31c2 2 6 2 8 0" : "M21 31.500h6"));
  }
  return { item, crate, lid, face };
})();
