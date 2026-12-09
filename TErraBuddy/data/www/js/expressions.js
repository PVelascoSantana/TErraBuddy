// Provisional 128×128 web geometry. No environmental evaluation lives here.
// The later OLED increment will export reviewed shared definitions to C++.
export const STATES = {
  HAPPY: {label: '¡Estoy genial!', message: '¡Estoy genial!', detail: ''},
  THIRSTY: {label: 'Tengo sed', message: 'Tengo sed', detail: 'Comprueba el suelo antes de regar.'},
  OVERWATERED: {label: 'Demasiada agua', message: 'Demasiada agua', detail: 'Deja que el suelo se seque antes de volver a regar.'},
  HOT: {label: 'Tengo calor', message: 'Tengo calor', detail: 'Revisa la temperatura y las fuentes de calor cercanas.'},
  COLD: {label: 'Tengo frío', message: 'Tengo frío', detail: 'Revisa la temperatura y las corrientes de aire frío.'},
  LOW_LIGHT: {label: 'Necesito más luz', message: 'Necesito más luz', detail: 'Revisa la ubicación: la falta de luz diaria persiste.'},
  EXCESS_LIGHT: {label: 'Demasiada luz', message: 'Demasiada luz', detail: 'Busca una ubicación menos iluminada.'},
  SLEEPING: {label: 'Zzz...', message: 'Zzz...', detail: 'Simulación: la detección automática de noche no está implementada.'},
  UNKNOWN: {label: 'Estado indeterminado', message: 'Estado indeterminado', detail: ''},
};

const GEOMETRY = {
  HAPPY: {eyes: ['M31 53Q38 41 45 53', 'M83 53Q90 41 97 53'], mouth: 'M49 73Q64 91 79 73'},
  THIRSTY: {eyes: ['M30 50 45 54', 'M83 54 98 50'], mouth: 'M58 78a6 8 0 1 0 12 0a6 8 0 1 0-12 0'},
  OVERWATERED: {eyes: ['M31 51 39 55 46 51', 'M82 51 90 55 97 51'], mouth: 'M47 80q8-10 16 0t17 0'},
  HOT: {eyes: ['M30 46 43 53 30 60', 'M98 46 85 53 98 60'], mouth: 'M51 79Q64 69 77 79'},
  COLD: {eyes: ['M30 52 46 52', 'M82 52 98 52'], mouth: 'M47 78 53 73 59 81 65 73 71 81 78 75'},
  LOW_LIGHT: {eyes: ['M33 48v12', 'M88 45v12'], mouth: 'M54 81Q64 75 74 81'},
  EXCESS_LIGHT: {eyes: ['M30 49 44 54 30 59', 'M98 49 84 54 98 59'], mouth: 'M52 80h24'},
  SLEEPING: {eyes: ['M30 51Q38 60 46 51', 'M82 51Q90 60 98 51'], mouth: 'M57 77Q64 83 71 77'},
  UNKNOWN: {eyes: ['M36 49v10', 'M90 44v16'], mouth: 'M56 79Q64 74 72 79'},
};

const PIXEL_GEOMETRY = {
  HAPPY: ['M29 55v-9h16v9', 'M83 55v-9h16v9', 'M49 74v8h30v-8'],
  THIRSTY: ['M29 49h17v6', 'M82 55v-6h17', 'M59 74h10v13H59Z'],
  OVERWATERED: ['M29 50h6v6h11', 'M82 56h11v-6h6', 'M47 80v-5h11v7h12v-7h11v5'],
  HOT: ['M29 46h8v6h8v6H29', 'M99 46h-8v6h-8v6h16', 'M51 81v-7h26v7'],
  COLD: ['M29 52h17', 'M82 52h17', 'M47 78h8v-5h8v9h8v-9h8v5'],
  LOW_LIGHT: ['M34 47v12', 'M88 44v12', 'M53 82v-6h22v6'],
  EXCESS_LIGHT: ['M29 47h8v6h8l-8 0v6h-8', 'M99 47h-8v6h-8l8 0v6h8', 'M52 80h24'],
  SLEEPING: ['M29 51v5h17v-5', 'M82 51v5h17v-5', 'M57 76v6h14v-6'],
  UNKNOWN: ['M35 49v10', 'M90 44v16', 'M55 80v-5h18v5'],
};

const NS = 'http://www.w3.org/2000/svg';
function node(tag, attributes = {}) {
  const element = document.createElementNS(NS, tag);
  Object.entries(attributes).forEach(([key, value]) => element.setAttribute(key, value));
  return element;
}

export function renderExpression(svg, state, pack = 'kawaii', animate = true) {
  const safeState = Object.hasOwn(STATES, state) ? state : 'UNKNOWN';
  const safePack = pack === 'classic' ? 'classic' : 'kawaii';
  if (svg.dataset.state === safeState && svg.dataset.pack === safePack && svg.dataset.animated === String(animate)) return;
  svg.dataset.state = safeState;
  svg.dataset.pack = safePack;
  svg.dataset.animated = String(animate);
  svg.setAttribute('aria-label', STATES[safeState].label);
  svg.replaceChildren();
  const title = node('title');
  title.textContent = STATES[safeState].label;
  svg.append(title);
  const geometry = GEOMETRY[safeState];
  const eyes = safePack === 'classic' ? PIXEL_GEOMETRY[safeState].slice(0, 2) : geometry.eyes;
  const mouth = safePack === 'classic' ? PIXEL_GEOMETRY[safeState][2] : geometry.mouth;
  const eyeGroup = node('g', {class: animate && safeState !== 'SLEEPING' ? 'expression-eyes' : ''});
  const face = node('g', {fill: 'none', stroke: 'currentColor', 'stroke-width': safePack === 'classic' ? 5 : 4.5, 'stroke-linecap': safePack === 'classic' ? 'square' : 'round', 'stroke-linejoin': 'round', class: animate && safeState === 'SLEEPING' ? 'expression-sleep' : ''});
  eyes.forEach(d => eyeGroup.append(node('path', {d})));
  face.append(eyeGroup, node('path', {d: mouth, class: animate && safeState === 'COLD' ? 'expression-cold' : ''}));
  svg.append(face);
  if (safePack === 'kawaii') {
    svg.append(node('ellipse', {cx: 27, cy: 68, rx: 9, ry: 4, fill: '#ad5c48', opacity: .38}), node('ellipse', {cx: 101, cy: 68, rx: 9, ry: 4, fill: '#ad5c48', opacity: .38}));
  }
  if (safeState === 'HOT' || safeState === 'OVERWATERED') {
    svg.append(node('path', {d: 'M108 28q-12 17 0 17t0-17', fill: 'currentColor', opacity: .6, class: animate ? 'expression-accent' : ''}));
  }
  if (safeState === 'SLEEPING') {
    svg.append(node('path', {d: 'M102 27h13l-13 13h13', stroke: 'currentColor', 'stroke-width': 3, fill: 'none', class: animate ? 'expression-accent' : ''}));
  }
}
