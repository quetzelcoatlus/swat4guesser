# How it works

Compiling and running are described in the [README](../README.md).

## How spots are chosen

1. A random point on a `ReachSpec`, the walkable links the game's own path builder stored in each map.
2. A trace down to the floor. The point is dropped if the surface is not the one the link runs on.
3. The eye goes 116 units above the floor (`SwatPawn`: collision 68 + eye 48).
4. Twelve directions are probed with small depth renders. Views into a wall, into the void, nearly black or
   featureless are dropped, and one of the best four is used.
5. Spots are spread out by taking the candidate farthest from those already chosen.

## Doors and deleted actors

- Actors with `bDeleteMe` set were deleted in the editor but are still in the file. They are not drawn.
- Doors with `bNoDoor` set (for example `Generic_DoorwayWithoutDoor`) are empty doorways.
- `InitialPosition` 1 and 2 mean the door starts open. The 90 degree opening angle is an assumption.
- A double door's `StaticMesh` is only a stand-in. The real leaf is `OneOfDoubleDoorsSM`, drawn twice, mirrored.

## Scoring

Wrong map: 0. Right map: `5000 * exp(-(d / (0.2 * map diagonal))^1.5)`, where `d` is the distance beyond the first
2 m. On the wrong floor the height difference counts three times. The constants are at the top of
`web/frontend/js/rules.js`.

## Rounds and time

The player picks 15, 30 or 60 seconds per frame. The clock starts when the frame has loaded. When it runs out the pin
counts where it is; without a pin the frame scores 0. Frames already shown are remembered in the browser and come back
only when all 30 of their map have been used.

## Leaderboard

`web/backend/leaderboard.js` is the only server code: `GET` and `POST /api/scores`, stored in a Cloudflare D1
database bound as `DB`. The table is created on first use. One row per nickname (any letter case) and time, holding the best score.
`tools/serve.mjs` runs the same script on Node's SQLite, with the scores in `build/leaderboard-<port>.db`.

Scores are sent by the browser and only checked for range, and the answers are in `web/frontend/data/manifest.js`, so
someone with developer tools can cheat. Nicknames are not protected. To remove an entry, run this in the D1 console:
`DELETE FROM scores WHERE seconds = 30 AND name = 'nickname';`

## Publishing on Cloudflare Pages

`node tools/pack_zip.mjs` puts the frontend and backend together in `build/s4g-game.zip`. Use **Pages** drag-and-drop, not **Workers > Upload your
static files** (that path rejects `_routes.json`).

1. Create a D1 database (D1 SQL database in the dashboard).
2. Workers & Pages > Create application > **Continue to Pages** > drag-and-drop `build/s4g-game.zip`.
3. Settings > Bindings > Add > D1 database: variable name `DB`, pick the database.
4. Create a new deployment with the same zip (bindings apply after redeploy).

On any other static host the game works too, but without the leaderboard.

## Checks

`node tools/regress.mjs save` before a renderer change and `check` after it: compares eight renders byte for byte.
