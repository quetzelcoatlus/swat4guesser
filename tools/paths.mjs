// Paths shared by the scripts. The game content comes from S4G_CONTENT, or SWAT4/Content in the project folder.
import fs from 'node:fs';
import path from 'node:path';

export const root = path.resolve(import.meta.dirname, '..');
export const frontend = path.join(root, 'web', 'frontend');
export const backend = path.join(root, 'web', 'backend');
export const gameData = path.join(frontend, 'data');

const stop = (message) => { console.error(message); process.exit(1); };

export function findExe() {
  const exe = path.join(root, 'build', process.platform === 'win32' ? 's4g.exe' : 's4g');
  return fs.existsSync(exe) ? exe : stop(`${exe} not found. Compile it first, see README.md.`);
}

export function findContent() {
  const dir = path.resolve(process.env.S4G_CONTENT || path.join(root, 'SWAT4', 'Content'));
  return fs.existsSync(path.join(dir, 'Maps')) ? dir
    : stop(`No Maps folder in ${dir}. Set S4G_CONTENT to the Content folder of your SWAT 4 installation.`);
}
