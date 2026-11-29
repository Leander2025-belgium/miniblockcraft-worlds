// TERRANOVA 16.2 — treinlijnen door Megatower Grand Central en vaste spoortoewijzing.
// Twee lijnen over dezelfde spoorlijn (Westkust – Grand Central – Luchthaven): de Intercity en de Sprinter. Elke lijn
// heeft eigen perronsporen in Grand Central; per vertrek ligt het spoor vast (rotatie over de sporen van de lijn, zodat
// opeenvolgende treinen niet hetzelfde spoor nemen). Gebruikt door de planner/vertrekborden (js/megaplan.js) en door
// de treindienstleiding in het verkeer (js/traffic.js): een trein rijdt naar zijn geplande spoor als het vrij is,
// anders naar een ander vrij spoor van zijn lijn (spoorwijziging), en pas als dat ook niet kan naar een willekeurig
// vrij spoor. Zonder three.js (ook voor de worker en de tests).
// dir 0 = oostwaarts (naar de Luchthaven, sporen 1–11), dir 1 = westwaarts (naar de Westkust, sporen 12–22)
export const TRAIN_LINES = [
  { id: 'IC', name: 'Intercity', color: '#f1c40f', tracks: [[1, 2, 3, 4, 5, 6], [12, 13, 14, 15, 16, 17]], off: [120, 420], share: 0.55 },
  { id: 'S1', name: 'Sprinter', color: '#2e86de', tracks: [[7, 8, 9, 10, 11], [18, 19, 20, 21, 22]], off: [300, 600], share: 0.45 },
];
export const trainLine = (id) => TRAIN_LINES.find(L => L.id === id) || TRAIN_LINES[0];
// gepland spoor voor het k-de vertrek van een lijn in een richting
export function plannedTrack(id, dir, k) { const g = trainLine(id).tracks[dir ? 1 : 0]; return g[((k % g.length) + g.length) % g.length]; }
// richting van een perronspoor
export const trackDir = (trk) => (trk >= 12 ? 1 : 0);
// welke lijn hoort bij een perronspoor
export const lineOfTrack = (trk) => (TRAIN_LINES.find(L => L.tracks[trackDir(trk)].includes(trk)) || TRAIN_LINES[0]).id;
