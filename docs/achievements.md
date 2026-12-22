# RetroAchievements in the web build

The web core runs Dolphin's own RetroAchievements client (`Core/AchievementManager`,
rcheevos' `rc_client`). Desktop libretro builds leave achievements to the frontend
(RetroArch); EmulatorJS has none, so the web build (`EMSCRIPTEN`) turns
`USE_RETRO_ACHIEVEMENTS` on.

## Casual mode only

Hardcore stays off (`RA_HARDCORE_ENABLED=false`). RetroAchievements accepts hardcore
unlocks only from emulators it has approved, and an emulator can apply only after
six months of public releases, with no save-state loading, rewind, slow motion or
cheats in hardcore. Casual (softcore) unlocks are open to any client that names
itself with a unique User-Agent.

## How a game signs in

The page sets two globals before the core starts (the arcade's `player.html`, from
`&ra=` in its address):

| Global | What |
|---|---|
| `DOLPHIN_RA_USER` | the player's RetroAchievements username |
| `DOLPHIN_RA_HOST` | the host the client talks to: the arcade service's proxy, `<site>/arcade/api/ra` |

`DolphinLibretro/Boot.cpp` (`StartWebAchievements`) reads them on the main thread just
before booting, sets the RA config (enabled, username, host, casual, progress /
leaderboard / challenge indicators on, Discord off) and calls
`AchievementManager::Init`. Boot then loads the game's achievements as on desktop
(discs only; a `.dol` / `.elf` boots without them).

The token is the placeholder `ARCADE`. The arcade service keeps the player's real token
(from linking their account there, encrypted), swaps it in on the way to
RetroAchievements and never sends it back, so the page never has it. The service is
also where the client names itself, `JLArcade/<version> (Web) dolphin/<commit>`: a page
can't set its own User-Agent.

## Requests: `Common/HttpRequest.cpp`

No sockets in a browser, so the web build's `HttpRequest` is a synchronous
`XMLHttpRequest` (`dolphin_http_sync`) made on the calling thread. That has to be a
worker: Dolphin's work queues (`AchievementManagerQueue`), never the main thread,
where it fails instead of freezing the page. Only the page's own site: anything else is
refused (logged as `[http] not this site`). Each request carries `X-Arcade: 1`, which
the arcade service asks of every call. Failures are logged as `[http] …`.

Badges aren't fetched in the web build (`FetchBadge`): the page shows them itself,
through the arcade service (`/arcade/api/ra/badge/<name>.png`), since a
cross-origin-isolated page can't load them from RetroAchievements' image host directly.

## What the page reads

| Export | Returns |
|---|---|
| `dolphin_ra_events()` | a JSON array of what happened since the last call |
| `dolphin_ra_summary()` | JSON: `{ enabled, user: { name, score }, game: { id, title, badge, total, unlocked, points, pointsUnlocked, presence, achievements: [...] } }` |
| `dolphin_http_stats()` | `client=<requests the client made> sent=<sent> last=<last status> <last failure>`, for checking the bridge from the page |

Events (`AchievementManager::WebTakeEvents`, at most 200 waiting):

| `type` | Fields |
|---|---|
| `login` | `ok`, `result`, `error` |
| `game` | `ok` (a set was found), `result`, `title`, `error` |
| `unlock` | `achievement` |
| `progress` | `achievement` (`progress` text, `percent`) |
| `challenge` | `show`, `achievement` |
| `leaderboard` | `state` (`started` / `failed` / `submitted`), `title`, `description`, `value` |
| `mastered` | |
| `error` | `message`, `api` |

An achievement is `{ id, title, description, points, badge, unlocked, unlockedAt,
progress, percent, rarity }`.

## Boot clears the game twice

`CloseGame` empties the request queue. Boot calls it twice (`BootManager`, and when the
game ID arrives), and on the web the sign-in is still on its way then (desktop signs in
long before booting). So in the web build `CloseGame` empties the queue only when a
game's achievements are loaded; otherwise the sign-in would be dropped and rcheevos would
wait for it for ever.

The page polls both about once a second while a game runs (`window.jlRaEvents`,
`window.jlRaSummary` in the arcade's `player.html`).
