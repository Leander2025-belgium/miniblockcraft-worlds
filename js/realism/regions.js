// TERRANOVA 19.0 — gebieden waar de herbruikbare realistische laag (js/realism/surface.js) actief is, per wereld.
// Rechthoeken in wereldcoördinaten [x0, x1) × [z0, z1). Klein houden: elk gebied kost geheugen en tekenwerk.
// Zonder import van de generator (game.js laadt dit statisch); tools/check-realism19.mjs controleert dat de
// boulevard overeenkomt met BOULEVARD in js/greenisland.js.
export const REGIONS_GREEN = [
  // Grand Shopping Boulevard (Munkbay): rijweg, tram, fietspad, stoepen en terrassen tot aan de gevels
  { name: 'Grand Shopping Boulevard', x0: 129240, x1: 131161, z0: 27906, z1: 27956 },
  // 19.0: rondom Munkbay Grand Central (stationsgebouw ± 60 m; in de hal zelf vervangt de laag niets: het dek ligt erboven)
  { name: 'Munkbay Grand Central stationsplein', x0: 130222, x1: 130779, z0: 27290, z1: 27710 },
];
