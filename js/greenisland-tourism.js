// TERRANOVA 18.1 — toerisme in Munkbay (Greenisland): de trekpleisters van de Mega Revolution. Rond deze plekken zijn
// overdag (9–20 u) veel meer reizigers toerist (js/travelers.js pickType); de lijst is ook de toeristische route op het
// infobord (naam, korte uitleg). Coördinaten in meters (blokken), zonder three.js.
export const TOURIST_SPOTS = [
  { name: 'Munkbay Grand Central', x: 130500, z: 27500, r: 420, info: '30 treinsporen op +1, 10 tram- en 15 busperrons, metrohal op −1, winkelgalerij' },
  { name: 'Munkbay Grand Mall', x: 129791, z: 28051, r: 260, info: '6 verdiepingen winkels rond een atrium, bioscoop, foodcourt en dakterras bovenaan' },
  { name: 'Grand Central Hotel', x: 130991, z: 27991, r: 150, info: 'hotel van 22 verdiepingen naast het station' },
  { name: 'Promenade van Munkbay', x: 136150, z: 31000, r: 900, info: 'boulevard langs de baai met palmen, lantaarns en banken' },
  { name: 'Jachthaven Munkbay', x: 136510, z: 30610, r: 350, info: 'steigers met zeil- en motorboten' },
  { name: 'Grand Hotel Munkbay Bay', x: 135911, z: 30511, r: 200, info: 'hotel aan de baai' },
  { name: 'Viridian Sky Hotel', x: 135671, z: 31831, r: 200, info: 'hoogste hotel van de baai (26 verdiepingen)' },
];
export function touristSpotNear(x, z) { for (const s of TOURIST_SPOTS) if (Math.hypot(x - s.x, z - s.z) < s.r) return s; return null; }
