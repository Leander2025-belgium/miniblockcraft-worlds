// TERRANOVA 16.2 — treinlijnen door Megatower Grand Central en vaste spoortoewijzing.
// Vier lijnen (17.0; 16.2: twee) over dezelfde spoorlijn (Westkust – Grand Central – Luchthaven): hogesnelheidstrein,
// Intercity, Sprinter en regionale trein. Elke lijn
// heeft eigen perronsporen in Grand Central; per vertrek ligt het spoor vast (rotatie over de sporen van de lijn, zodat
// opeenvolgende treinen niet hetzelfde spoor nemen). Gebruikt door de planner/vertrekborden (js/megaplan.js) en door
// de treindienstleiding in het verkeer (js/traffic.js): een trein rijdt naar zijn geplande spoor als het vrij is,
// anders naar een ander vrij spoor van zijn lijn (spoorwijziging), en pas als dat ook niet kan naar een willekeurig
// vrij spoor. Zonder three.js (ook voor de worker en de tests).
// dir 0 = oostwaarts (naar de Luchthaven, sporen 1–11), dir 1 = westwaarts (naar de Westkust, sporen 12–22)
export const TRAIN_LINES = [ // TERRANOVA 17.0: vier lijnen, elk met eigen perronsporen (oost: 1–11, west: 12–22)
  { id: 'HST', name: 'Hogesnelheidstrein', color: '#c0392b', tracks: [[1, 2], [12, 13]], off: [60, 360], share: 0.2, model: 'ice' },
  { id: 'IC', name: 'Intercity', color: '#f1c40f', tracks: [[3, 4, 5, 6], [14, 15, 16, 17]], off: [120, 420], share: 0.35, model: 'regio' },
  { id: 'S1', name: 'Sprinter', color: '#2e86de', tracks: [[7, 8, 9], [18, 19, 20]], off: [300, 600], share: 0.25, model: 'regio' },
  { id: 'R', name: 'Regionale trein', color: '#27ae60', tracks: [[10, 11], [21, 22]], off: [240, 540], share: 0.2, model: 'regio' },
];
// lijn kiezen volgens het aandeel (voor treinen die niet op een perronspoor verschijnen)
export function pickTrainLine(r) { let a = 0; for (const L of TRAIN_LINES) { a += L.share; if (r < a) return L.id; } return TRAIN_LINES[TRAIN_LINES.length - 1].id; }
export const trainLine = (id) => TRAIN_LINES.find(L => L.id === id) || TRAIN_LINES[0];
// gepland spoor voor het k-de vertrek van een lijn in een richting
export function plannedTrack(id, dir, k) { const g = trainLine(id).tracks[dir ? 1 : 0]; return g[((k % g.length) + g.length) % g.length]; }
// richting van een perronspoor
export const trackDir = (trk) => (trk >= 12 ? 1 : 0);
// welke lijn hoort bij een perronspoor
export const lineOfTrack = (trk) => (TRAIN_LINES.find(L => L.tracks[trackDir(trk)].includes(trk)) || TRAIN_LINES[0]).id;
