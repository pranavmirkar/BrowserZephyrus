// Northern lights after dark, a rainbow by day: the website's hero shader
// (zephyrus-site src/redesign/NorthernLights.tsx), unchanged, driven without
// React. One fragment shader at reduced resolution, 30 fps, only while the tab
// is visible; a single still frame with reduced motion; nothing without WebGL
// (the CSS glow under the canvas stays).

const VERT = `
attribute vec2 p;
void main() { gl_Position = vec4(p, 0.0, 1.0); }
`;

const FRAG = `
precision highp float;
uniform vec2 uRes;
uniform float uTime;
uniform float uDark;
uniform float uFoot;
uniform float uBow;

float hash(vec2 p) {
  p = fract(p * vec2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return fract(p.x * p.y);
}
float noise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  vec2 u = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x),
             mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float fbm(vec2 p) {
  float v = 0.0, a = 0.5;
  for (int i = 0; i < 5; i++) {
    v += a * noise(p);
    p = p * 2.03 + vec2(1.7, 9.2);
    a *= 0.5;
  }
  return v;
}

/* where a curtain's lower edge sits at x: slow folds plus a faster ripple */
float edgeAt(float x, float base, float amp, float freq, float speed, float seed, float t) {
  float w = fbm(vec2(x * freq * 0.55 + seed, t * speed * 0.45));
  float w2 = noise(vec2(x * freq * 1.7 - t * speed * 0.9, seed * 3.1));
  return base + amp * ((w - 0.5) * 2.6 + (w2 - 0.5) * 0.55);
}

/* one curtain: lower edge near 'base', light rising 'height' above it */
vec3 curtain(vec2 uv, float base, float amp, float freq, float speed, float height, float seed, float t) {
  float x = uv.x;
  float e = edgeAt(x, base, amp, freq, speed, seed, t);
  float d = uv.y - e;
  if (d < -0.05) return vec3(0.0);
  /* where the curtain turns towards you its rays bunch up and it brightens */
  float slope = (edgeAt(x + 0.012, base, amp, freq, speed, seed, t) - e) / 0.012;
  float fold = 1.0 + 1.3 * smoothstep(0.25, 2.2, abs(slope));

  /* a crisp lower edge; most light just above it, a long faint tail upward */
  float dd = max(d, 0.0);
  float lower = smoothstep(-0.012, 0.004, d);
  float body = 0.6 * exp(-dd / (height * 0.2)) + 0.4 * exp(-dd / height);

  /* rays run along the field lines, fixed to the curtain, travelling along it */
  float rx = x * freq * 19.0 + e * 30.0 + seed * 3.0;
  float r1 = noise(vec2(rx - t * 0.7, t * 0.3 + seed));
  float r2 = noise(vec2(rx * 2.9 + t * 0.4, t * 0.7 - seed));
  float r = r1 * 0.65 + r2 * 0.35;
  /* some stretches are sharply rayed, others a smooth glowing band */
  float rayed = smoothstep(0.25, 0.75, noise(vec2(x * freq * 0.9 + seed * 5.0, t * 0.04)));
  float rays = mix(0.75 + 0.5 * r, pow(r, 2.4) * 2.4 + 0.08, rayed);
  /* rays reach higher than the body */
  body = mix(body, exp(-dd / (height * 1.8)), smoothstep(0.45, 0.95, r1) * rayed * 0.6);

  /* bright and dark stretches along the curtain, slowly changing */
  float patch = smoothstep(0.25, 0.7, fbm(vec2(x * freq * 0.3 - t * speed * 0.25, seed * 1.7 + t * 0.03)));
  float pulse = 0.85 + 0.15 * sin(t * 0.55 + seed * 2.1 + x * 0.9);

  float I = lower * body * rays * patch * pulse * fold;

  /* 557.7 nm oxygen green through the body, a thin pink fringe at the bottom,
     and only faint red-violet at the top where the air is thin */
  float h = dd / height;
  vec3 green = vec3(0.24, 1.00, 0.50);
  vec3 cyan = vec3(0.18, 0.95, 0.68);
  vec3 violet = vec3(0.55, 0.32, 0.95);
  vec3 red = vec3(0.95, 0.25, 0.42);
  vec3 col = mix(green, cyan, smoothstep(0.1, 0.5, h) * 0.3);
  col = mix(col, violet, smoothstep(0.7, 1.7, h) * 0.65);
  col = mix(col, red, smoothstep(1.4, 2.8, h) * 0.6);
  col = mix(col, vec3(1.0, 0.42, 0.72), (1.0 - smoothstep(0.0, 0.03, d)) * 0.4 * lower);
  return col * I;
}

/* ---- the rainbow (light mode) ----
   Each of 24 wavelengths makes its own bow: the Airy pattern a water drop
   gives, peaking just inside its geometric angle, with faint repeats further
   in (the supernumerary fringes) and nothing outside. Each is nudged by up to
   a quarter degree for the width of the sun's disc. Added up, they give red
   outside and violet inside, soft pastel blends, and fringes that wash out
   after the first one or two, as in a real sky. The secondary bow is the same
   pattern turned outward, colours reversed, fainter and wider. */
float bump(float x, float c, float w) {
  float u = (x - c) / w;
  return max(0.0, 1.0 - u * u);
}
vec3 spectrum(float l) {
  return vec3(bump(l, 605.0, 85.0) + 0.3 * bump(l, 405.0, 30.0), bump(l, 540.0, 70.0), bump(l, 450.0, 55.0));
}
float airy(float z) {
  if (z < 0.0) return 0.85 * exp(-1.6 * pow(-z, 1.5));
  float s = sin(0.6667 * pow(z, 1.5) + 0.7854);
  /* real drops come in many sizes, so the fringes blur into an even glow
     after the first one or two, and the glow itself thins out inward */
  float fringe = 0.5 + (s * s - 0.5) * exp(-0.5 * z);
  return fringe / sqrt(z + 0.35) * exp(-0.06 * z);
}
vec3 bow(float th, float red, float vio, float s, float sgn) {
  vec3 acc = vec3(0.0), w = vec3(0.0);
  for (int i = 0; i < 24; i++) {
    float f = (float(i) + 0.5) / 24.0;
    float l = mix(400.0, 700.0, f);
    float sun = (fract(float(i) * 0.618034) - 0.5) * 0.5;
    float thl = mix(vio, red, f) + sun;
    float sl = s * pow(l / 600.0, 0.667);
    vec3 c = spectrum(l);
    acc += c * airy(sgn * (thl - th) / sl);
    w += c;
  }
  return acc / w;
}
vec3 rainbow(vec2 uv, float t) {
  float A = uRes.x / uRes.y;
  vec2 ctr = vec2(A * 0.5, mix(-0.42, -0.30, uFoot));
  float R = mix(1.05, 0.78, uFoot);
  vec2 d = uv - ctr;
  float th = length(d) / R * 42.0;
  /* rain is patchy, so the bow is brighter in some stretches; the legs are brighter */
  float phi = atan(d.x, d.y);
  float along = 0.5 + 0.5 * smoothstep(0.2, 0.75, fbm(vec2(phi * 2.2 + 5.0, t * 0.035)));
  along *= 1.0 + 0.35 * smoothstep(0.3, 1.0, abs(phi));
  /* inside the primary every colour overlaps, so the sky there is brighter;
     only visible where the bow is added light over a sky */
  vec3 glow = vec3(0.07) * smoothstep(41.5, 37.0, th) * smoothstep(5.0, 30.0, th) * uDark;
  vec3 c = vec3(0.0);
  if (th > 36.0 && th < 57.0) {
    c += bow(th, 42.35, 40.55, 0.30, 1.0);
    c += bow(th, 50.4, 53.5, 0.62, -1.0) * 0.3;
  }
  c *= along;
  /* on a white page white light is invisible: keep only the colour in it */
  c = mix(c - vec3(min(c.r, min(c.g, c.b))) * 0.9, c, uDark);
  return c + glow * along;
}

void main() {
  vec2 frag = gl_FragCoord.xy;
  vec2 uv = frag / uRes.y;
  float t = uTime;
  vec3 c = vec3(0.0);

  if (uBow > 0.5) {
    c = rainbow(uv, t);
  } else if (uFoot < 0.5) {
    /* hero: curtains rising from behind the stage */
    c += curtain(uv, 0.55, 0.11, 1.05, 0.11, 0.36, 1.3, t);
    c += curtain(uv, 0.66, 0.08, 1.55, 0.08, 0.24, 7.9, t) * 0.6;
    c += curtain(uv, 0.44, 0.07, 0.75, 0.14, 0.46, 4.2, t) * 0.55;
  } else {
    /* footer: curtains hanging across the evening sky */
    c += curtain(uv, 0.30, 0.10, 1.30, 0.10, 0.38, 2.6, t);
    c += curtain(uv, 0.48, 0.08, 1.90, 0.08, 0.26, 9.1, t) * 0.6;
    c += curtain(uv, 0.18, 0.05, 0.95, 0.13, 0.50, 5.7, t) * 0.45;
  }

  /* no visible edges: fade out at the sides, the top and the bottom */
  vec2 q = frag / uRes;
  float fx = smoothstep(0.0, 0.16, q.x) * smoothstep(1.0, 0.84, q.x);
  float fy = smoothstep(1.0, mix(0.72, 0.86, uBow), q.y) * smoothstep(0.0, uBow > 0.5 ? mix(0.10, 0.25, uFoot) : mix(0.10, 0.04, uFoot), q.y);
  c *= fx * fy;

  c = 1.0 - exp(-c * (uBow > 0.5 ? mix(2.2, 2.0, uDark) : mix(3.6, 1.7, uDark)));
  float a = max(max(c.r, c.g), c.b);
  vec3 hue = c / max(a, 1e-4);
  /* on a white page light can't add brightness, so it is drawn as deeper ink */
  hue = mix(pow(hue, vec3(uBow > 0.5 ? 1.15 : 1.5)) * 0.9, hue, uDark);
  a = min(1.0, a * mix(uBow > 0.5 ? 0.75 : 1.15, 1.0, uDark));
  gl_FragColor = vec4(hue * a, a);
}
`;

const SPEED = 1.8;

function compile(gl, type, src) {
  const s = gl.createShader(type);
  if (!s) return null;
  gl.shaderSource(s, src);
  gl.compileShader(s);
  return s;
}

export function startSky(canvas) {
  const still = matchMedia('(prefers-reduced-motion: reduce)');
  let t = 40 + Math.random() * 400;
  let last = 0;
  let raf = 0;
  let bow = false;
  let draw = () => {};

  const gl = canvas.getContext('webgl', {
    alpha: true,
    premultipliedAlpha: true,
    antialias: false,
    powerPreference: 'low-power',
  });
  if (!gl) return;
  const vs = compile(gl, gl.VERTEX_SHADER, VERT);
  const fs = compile(gl, gl.FRAGMENT_SHADER, FRAG);
  const prog = gl.createProgram();
  if (!vs || !fs || !prog) return;
  gl.attachShader(prog, vs);
  gl.attachShader(prog, fs);
  gl.linkProgram(prog);

  const size = () => {
    const r = canvas.getBoundingClientRect();
    const scale = Math.min(window.devicePixelRatio || 1, 2) * 0.55;
    const w = Math.max(1, Math.round(r.width * scale));
    const h = Math.max(1, Math.round(r.height * scale));
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
      draw();
    }
  };

  const frame = (now) => {
    raf = 0;
    if (document.hidden || still.matches) return;
    if (last) {
      const dt = (now - last) / 1000;
      if (dt < (bow ? 1 / 12.5 : 1 / 31)) {
        raf = requestAnimationFrame(frame);
        return;
      }
      t += Math.min(dt, 0.1) * SPEED;
    }
    last = now;
    draw();
    raf = requestAnimationFrame(frame);
  };
  const start = () => {
    if (!raf && !document.hidden && !still.matches) {
      last = 0;
      raf = requestAnimationFrame(frame);
    }
  };

  const ready = () => {
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) return;
    gl.useProgram(prog);
    const buf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
    const loc = gl.getAttribLocation(prog, 'p');
    gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, 2, gl.FLOAT, false, 0, 0);
    const uRes = gl.getUniformLocation(prog, 'uRes');
    const uTime = gl.getUniformLocation(prog, 'uTime');
    const uDark = gl.getUniformLocation(prog, 'uDark');
    const uFoot = gl.getUniformLocation(prog, 'uFoot');
    const uBow = gl.getUniformLocation(prog, 'uBow');
    gl.uniform1f(uFoot, 0);
    draw = () => {
      gl.viewport(0, 0, canvas.width, canvas.height);
      gl.uniform2f(uRes, canvas.width, canvas.height);
      gl.uniform1f(uTime, t);
      const dark = document.documentElement.dataset.theme === 'dark';
      bow = !dark;
      gl.uniform1f(uBow, bow ? 1 : 0);
      gl.uniform1f(uDark, dark ? 1 : 0);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
    };
    size();
    draw();
    start();
  };

  const par = gl.getExtension('KHR_parallel_shader_compile');
  if (par) {
    const check = () => {
      if (gl.getProgramParameter(prog, par.COMPLETION_STATUS_KHR)) ready();
      else requestAnimationFrame(check);
    };
    check();
  } else {
    ready();
  }

  new ResizeObserver(size).observe(canvas);
  new MutationObserver(() => draw()).observe(document.documentElement, {
    attributes: true,
    attributeFilter: ['data-theme'],
  });
  document.addEventListener('visibilitychange', start);
  still.addEventListener('change', () => {
    draw();
    start();
  });
}
