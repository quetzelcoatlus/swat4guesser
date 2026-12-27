// What tools/build_game.mjs made: the maps with their floors, and the frames. data/manifest.js loads before this.
export const data = window.S4G_DATA;
export const mapById = new Map(data.maps.map((m) => [m.id, m]));
