"""Player of the particles of `Assets/Particles` (decoding in docs/public/TECHNICAL_NOTES.md, section Particles).

Usage: py -3.11 tools/particles.py            writes analysis/ui/particles.html (all emitters, looping)
     py -3.11 tools/particles.py NAME...    only the stated ones

The simulation in JavaScript follows the game's code ([Read]):
- emitter update `0x0020bb40`, creation `0x0020da70` (screen position / 100, y upwards),
  file loading `0x0020e1f8`, randoms `0x0020aab0` `0x0020ab88` `0x0020ac18` `0x0020ae80`,
  linear interpolators `0x00209b50` `0x00209bd0`, squares `0x001e6dc8`.
[Hypothesis]: 1 unit = 100 points of the 1024x768 canvas; vertex colour multiplied by the texture without the PS2
doubling; additive blending = source*alpha + destination. To be compared with the game.
"""
import base64
import json
import re
import sys
from pathlib import Path
from xml.etree import ElementTree

sys.path.insert(0, str(Path(__file__).parent))
from xml_binary import load, to_text  # noqa: E402

PARTICLES = Path("analysis/pak/Assets/Particles")
TEXTURES = Path("analysis/png/Assets/Particles")


def read_particle(name):
    document = load(PARTICLES / f"{name}.xml")[0]
    text = to_text(next(c for c in document["children"] if isinstance(c, dict)))
    text = re.sub(r' 0="[^"]*"', "", text)  # NewRuin.xml: spurious attribute on the Number tag, ignored by the game
    return ElementTree.fromstring(text)


def number(node, key, default=0.0):
    return float(node.get(key)) if node is not None and node.get(key) is not None else default


def definition(name):
    """Values read by `0x0020e1f8` (tags and attributes of the XML) into a dictionary for JavaScript."""
    root = read_particle(name)
    get = lambda tag: root.find(tag)  # noqa: E731
    number_, graphics, animation = get("Number"), get("Graphics"), get("Animation")
    position, velocity, gravity, forces = get("Position"), get("Velocity"), get("Gravity"), get("Forces")
    shape, move = get("Shape"), get("AnimPosition")
    return {
        "name": name, "texture": root.get("texture"), "lifetime": float(root.get("lifetime")) / 1000,
        "max": int(number(number_, "max")), "release": int(number(number_, "release")),
        "interval": number(number_, "interval"), "life": number(number_, "life"), "total": int(number(number_, "total")),
        "additive": graphics.get("blend") != "alpha", "size": number(graphics, "size"),
        "color": [number(graphics, k) for k in "rgba"],
        "target": {"size": number(animation, "size"), "color": [number(animation, k) for k in "rgba"],
                   "start": number(animation, "start")},
        "position": [number(position, k) for k in "xyz"], "positionVar": number(position, "var"),
        "perimeter": position.get("perimeter") == "on", "planar": position.get("planar") == "on",
        "planes": position.get("planes", "000"),
        "velocity": [number(velocity, k) for k in "xyz"], "velocityVar": number(velocity, "var"),
        "velocityPlanar": velocity.get("planar") == "on", "velocityPlanes": velocity.get("planes", "000"),
        "gravity": [number(gravity, k) for k in "xyz"],
        "airResistance": forces.get("airresistance") != "off", "wind": forces.get("wind") == "on",
        "steps": int(number(shape, "steps", 1)),
        "move": None if move is None else {"vector": [number(move, k) for k in "xyz"], "var": number(move, "var"),
                                           "start": number(move, "start"), "end": number(move, "end")},
    }


SCRIPT = r"""
const DEFS = __DEFS__, TEX = __TEX__, W = 200, COLS = 8;
const rnd = (a, b) => a + (b - a) * Math.random();
// 0x0020aab0: random direction on the sphere (z uniform, x and y on the circle)
function sphere() { const z = rnd(-1, 1), a = rnd(-Math.PI, Math.PI), r = Math.sqrt(1 - z * z); return [Math.cos(a) * r, Math.sin(a) * r, z]; }
// 0x0020ab88: inside the sphere (uniform radius)
function ball() { const v = sphere(), k = rnd(0, 1); return v.map(c => c * k); }
// 0x0020ac18: direction in the chosen planes (components with a character other than '0'), normalised
function planar(mask) {
  const v = [0, 0, 0]; let any = false;
  for (let i = 0; i < 3; i++) if (mask[i] !== '0') { do v[i] = rnd(-1, 1); while (v[i] === 0); any = true; }
  if (!any) return v;
  const n = Math.hypot(...v); return v.map(c => c / n);
}
function planarBall(mask) { const v = planar(mask), k = rnd(0, 1); return v.map(c => c * k); }
const lerp = (a, b, f) => a + (b - a) * f;
// linear controller 0x00209b50: before `from` the initial value, after `to` the final one
const ramp = (t, from, to) => t < from ? 0 : t >= to ? 1 : (to === from ? 1 : (t - from) / (to - from));

function Emitter(def) {
  this.d = def; this.t = 0; this.last = 0; this.emitted = 0; this.ps = [];
  this.pos = def.position.slice(); this.var = def.positionVar;
}
Emitter.prototype.step = function (dt) {
  const d = this.d; this.t += dt;
  if (d.move) {  // 0x0020b6a0: the emitter's position and variance go from one value to the other between start and end
    const f = ramp(this.t, d.move.start, d.move.end);
    this.pos = d.position.map((c, i) => c + d.move.vector[i] * f); this.var = lerp(d.positionVar, d.move.var, f);
  }
  const ps = this.ps;
  for (let i = ps.length - 1; i >= 0; i--) {
    const p = ps[i], age = this.t - p.birth;
    if (d.life <= age) { ps.splice(i, 1); continue; }
    for (let k = 0; k < 3; k++) p.v[k] += d.gravity[k] * dt;
    if (d.airResistance) {  // without wind the speed decays by 1/s; with wind it tends to (0.5, 0, 0)
      if (!d.wind) for (let k = 0; k < 3; k++) p.v[k] -= p.v[k] * dt;
      else { const w = [0.5, 0, 0]; for (let k = 0; k < 3; k++) p.v[k] += (w[k] - p.v[k]) * dt; }
    }
    for (let k = 0; k < 3; k++) p.p[k] += p.v[k] * dt;
    const f = ramp(age, d.target.start, d.life);  // Animation: from `start` to the end of the life
    p.size = lerp(d.size, d.target.size, f); p.c = d.color.map((c, k) => lerp(c, d.target.color[k], f));
  }
  if (d.interval < this.t - this.last) {  // release: `release` particles every `interval`, at most `max` alive
    if (d.total && d.total <= this.emitted) return;
    this.last = this.t;
    for (let n = 0; n < d.release; n++) {
      if (d.total) this.emitted++;
      if (ps.length >= d.max) continue;
      const p = this.pos.slice();
      if (this.var) {
        const v = d.planar ? (d.perimeter ? planar(d.planes) : planarBall(d.planes)) : (d.perimeter ? sphere() : ball());
        for (let k = 0; k < 3; k++) p[k] += v[k] * this.var;
      }
      const vel = d.velocity.slice();
      if (d.velocityVar) {
        const v = d.velocityPlanar ? planarBall(d.velocityPlanes) : sphere();
        for (let k = 0; k < 3; k++) vel[k] += v[k] * d.velocityVar;
      }
      ps.push({ p, v: vel, birth: this.t, size: d.size, c: d.color.slice() });
    }
  }
};

const canvas = document.getElementById('c'), gl = canvas.getContext('webgl', { alpha: false, antialias: false });
const prog = gl.createProgram();
for (const [type, src] of [[gl.VERTEX_SHADER, 'attribute vec2 a;attribute vec2 u;attribute vec4 c;uniform vec2 s;varying vec2 vu;varying vec4 vc;void main(){vu=u;vc=c;gl_Position=vec4(a.x/s.x*2.0-1.0,1.0-a.y/s.y*2.0,0.0,1.0);}'],
    [gl.FRAGMENT_SHADER, 'precision mediump float;uniform sampler2D t;varying vec2 vu;varying vec4 vc;void main(){gl_FragColor=texture2D(t,vu)*vc;}']]) {
  const sh = gl.createShader(type); gl.shaderSource(sh, src); gl.compileShader(sh); gl.attachShader(prog, sh);
}
gl.linkProgram(prog); gl.useProgram(prog);
const buffer = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
for (const [name, size, offset] of [['a', 2, 0], ['u', 2, 8], ['c', 4, 16]]) {
  const loc = gl.getAttribLocation(prog, name); gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, size, gl.FLOAT, false, 32, offset);
}
gl.enable(gl.SCISSOR_TEST); gl.enable(gl.BLEND);
const textures = {};
function ready() {
  const rows = Math.ceil(DEFS.length / COLS);
  canvas.width = COLS * W; canvas.height = rows * (W + 22);
  gl.uniform2f(gl.getUniformLocation(prog, 's'), canvas.width, canvas.height);
  const cells = DEFS.map((d, i) => ({ d, e: new Emitter(d), x: (i % COLS) * W, y: Math.floor(i / COLS) * (W + 22), wait: 0 }));
  let before = performance.now();
  function frame(now) {
    const dt = Math.min((now - before) / 1000, 0.05); before = now;
    gl.viewport(0, 0, canvas.width, canvas.height); gl.scissor(0, 0, canvas.width, canvas.height);
    gl.clearColor(0, 0, 0, 1); gl.clear(gl.COLOR_BUFFER_BIT);
    for (const c of cells) {
      const d = c.d;
      if (d.lifetime && c.e.t >= d.lifetime) {  // lifetime 0: expiry 0 = never (0x0020d010), continuous emitter
        c.wait += dt; if (c.wait > 0.7) { c.e = new Emitter(d); c.wait = 0; } continue; }
      c.e.step(dt);
      gl.scissor(c.x, canvas.height - c.y - W, W, W);
      gl.clearColor(0.13, 0.13, 0.13, 1); gl.clear(gl.COLOR_BUFFER_BIT);
      gl.blendFunc(gl.SRC_ALPHA, d.additive ? gl.ONE : gl.ONE_MINUS_SRC_ALPHA);
      gl.bindTexture(gl.TEXTURE_2D, textures[d.texture]);
      const data = [];
      for (const p of c.e.ps) {
        for (let s = 0; s < d.steps; s++) {  // 0x001e6dc8: with `steps` > 1 a trail of copies, each 0.04 s behind and smaller by 0.05
          const k = d.steps > 1 ? s * 0.04 : 0, half = (p.size - (d.steps > 1 ? s * 0.05 : 0)) * 0.5;
          const x = (p.p[0] - k * p.v[0]) * 100 + W / 2 + c.x, y = c.y + W / 2 - (p.p[1] - k * p.v[1]) * 100, h = half * 100;
          const col = p.c;
          for (const [dx, dy, u, v] of [[-h, -h, 0, 0], [h, -h, 1, 0], [-h, h, 0, 1], [h, -h, 1, 0], [-h, h, 0, 1], [h, h, 1, 1]])
            data.push(x + dx, y + dy, u, v, col[0], col[1], col[2], col[3]);
        }
      }
      if (data.length) { gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(data), gl.DYNAMIC_DRAW); gl.drawArrays(gl.TRIANGLES, 0, data.length / 8); }
    }
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}
let pending = 0;
for (const name of Object.keys(TEX)) {
  pending++;
  const img = new Image();
  img.onload = () => {
    const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img);
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    textures[name] = t; if (--pending === 0) ready();
  };
  img.src = TEX[name];
}
"""


def page(names):
    defs = [definition(n) for n in names]
    textures = {d["texture"]: "data:image/png;base64," + base64.b64encode(
        (TEXTURES / f"{d['texture']}.png").read_bytes()).decode() for d in defs}
    columns, size, row = 8, 200, 22
    labels = "".join(
        f"<div style='position:absolute;left:{i % columns * size + 4}px;top:{i // columns * (size + row) + size + 3}px;"
        f"font:12px sans-serif;color:#ccc'>{d['name']} ({str(d['lifetime']) + ' s' if d['lifetime'] else 'continuo'}{', scia ' + str(d['steps']) if d['steps'] > 1 else ''})</div>"
        for i, d in enumerate(defs))
    script = SCRIPT.replace("__DEFS__", json.dumps(defs)).replace("__TEX__", json.dumps(textures))
    return ("<!DOCTYPE html><meta charset='utf-8'><title>Particelle</title><body style='margin:0;background:#000'>"
            f"<div style='position:relative;width:{columns * size}px'><canvas id='c'></canvas>{labels}</div>"
            f"<script>{script}</script>")


def main():
    names = sys.argv[1:] or sorted(p.stem for p in PARTICLES.glob("*.xml"))
    out = Path("analysis/ui/particles.html")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page(names), encoding="utf-8")
    print("written", out.resolve(), f"({len(names)} emitters)")


if __name__ == "__main__":
    main()
