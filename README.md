# Texture Pack Workshop

A Geometry Dash (Geode) mod for browsing, downloading and submitting texture packs, plus the server it talks to.

```
mod/      Geode mod (C++)
server/   Node.js server, deploys to Railway
```

## How it works

- A **Texture Workshop** button on the Settings page (under the vault lock) opens the **Texture Packs Workshop** screen: a framed list of packs over a custom background, with a search bar at the top of the frame.
- Packs are listed **newest first**. You can search by name or creator.
- The **i** button on a pack opens its info page, with its description and the **like** button.
- **Get** downloads the `.zip` into Texture Loader's packs folder. Apply it from the *Texture Packs* menu.
- The **refresh** button (bottom left) pulses and shows a `!` when a new pack is published while the screen is open.
- **Submit** (bottom right) uploads a `.zip`. Submissions stay hidden until **Zalith9** approves them.
- Zalith9 gets a **Review** button to approve or deny submissions, and a delete button on every pack. Zalith9's own uploads are published right away.

Accounts are verified with [Argon](https://github.com/GlobedGD/argon), so nobody can pretend to be Zalith9. The server checks the GD account behind every login.

## Deploying the server on Railway

1. Push this repo to GitHub.
2. In Railway, choose **New Project → Deploy from GitHub repo** and pick this repo.
3. Leave **Root Directory** empty. Railway reads `railway.json` and builds the root `Dockerfile` (Node 24). Setting it to `server` also works.
4. Add a **Volume** to the service and mount it at `/data`. Without a volume, uploaded packs are lost on every redeploy.
5. Under **Variables**, add:
   | Variable | Value |
   |---|---|
   | `DATA_DIR` | `/data` |
   | `ADMIN_USERNAMES` | `Zalith9` (comma-separated if you want more admins) |
   | `SESSION_SECRET` | optional: a long random string |
   | `MAX_UPLOAD_MB` | optional: defaults to `100` |
6. Under **Settings → Networking**, click **Generate Domain**. You get a URL like `https://texture-workshop-production.up.railway.app`.
7. Put that URL in `mod/mod.json` as the default of the `server-url` setting before building. Players can also change it in the mod's settings.

Check it works: `https://<your-domain>/api/health` should return `{"ok":true}`.

Run it locally with `cd server && npm install && npm start`. It listens on port 3000 and stores data in `server/data`. It needs Node 22.13 or newer.

### API

| Method | Path | Who |
|---|---|---|
| GET | `/api/packs?sort=recent\|downloads\|likes\|name&page=0&search=` | anyone |
| GET | `/api/packs/latest` | anyone (the mod polls this for the refresh badge) |
| GET | `/api/packs/:id/download`, `/api/packs/:id/icon` | anyone |
| POST | `/api/auth/login` `{token}` (Argon token) | anyone |
| POST | `/api/packs` (multipart: `name`, `description`, `file`) | logged in |
| POST | `/api/packs/:id/like` | logged in |
| GET | `/api/admin/pending` | admin |
| POST | `/api/admin/packs/:id/approve`, `/api/admin/packs/:id/deny` | admin |
| DELETE | `/api/admin/packs/:id` | admin |

A pack's icon is the `pack.png` inside its zip, if it has one.

## Building the mod

Every push to GitHub builds the mod for Windows, macOS, iOS and Android (`.github/workflows/build.yml`). Download the `.geode` file from the run's **Build Output** artifact.

To build locally with the [Geode CLI](https://docs.geode-sdk.org/): `cd mod && geode build`.

Requires Geode 6.1 / GD 2.2091. Dependencies: Texture Loader, Argon, Node IDs.
