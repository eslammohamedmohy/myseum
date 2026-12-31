# Myseum · A little world for someone special

A finished, independent romantic memory gallery. It is a static website with no framework, account setup, or Supabase dependency. The original Nadartist/EslamArtist projects were used only as visual references and were left unchanged.

## Preview it

1. Open PowerShell and go to the Myseum project folder:
   `cd "C:\Users\SDS Scholar\Documents\Codex\2026-12-30\new-chat\outputs\eslamartist-surprise"`
2. Start the local web server: `py -m http.server 8000`
3. Open `http://localhost:8000` in Chrome or Edge.
4. The demo passcode is `ESLAM`. The gallery starts in dark mode; its theme button remembers your choice.
5. Keep the PowerShell window open while previewing. Press Ctrl+C there to stop the server.

## Add a big batch of your own photos and videos

1. With the local server running, open `http://localhost:8000/media-manager.html`.
2. Select or drag in a batch of photos and videos. You can add more later; leave **Replace my previously imported collection** unchecked to keep the existing collection.
3. Click **Save files into Myseum** and choose the top-level `eslamartist-surprise` project folder in the folder picker.
4. The tool copies the media into `assets/user-media/`, prepares a poster for each video, compresses photos to WebP (up to 1800 px), and writes the gallery list automatically.
5. Return to `http://localhost:8000` and refresh. Once the first custom batch exists, it becomes the gallery content.

The importer runs on your computer and does not upload files. Use it locally before publishing. A GitHub Pages site cannot write new files into your computer's project folder. After importing, upload the **whole project folder** to your GitHub repository and publish the repository with GitHub Pages.

MP4 is the most compatible video format. Keep each video short and preferably under 50 MB. Videos are not fetched while browsing the masonry grid; they load when their detail card opens. Photos are lazy-loaded as visitors scroll. A collection of about 170 mixed photos and videos should be manageable when the videos are compressed.

## Where everything lives

- `media-manager.html` — bulk photo/video picker and importer.
- `assets/user-media/` — media copied by the importer. Replacing the collection clears only files in this folder.
- `data/user-media.js` — generated list of imported memories. Do not edit it by hand; import files through the media manager instead.
- `data/demo-content.js` — sample titles, descriptions, boards, soundtrack assignments, and the demo passcode. It remains as a fallback when no personal media has been imported.
- `assets/music/` — original demo soundtracks.
- `assets/myseum-mark.svg` — custom Myseum logo used as the favicon and in the website.
- `app.js`, `styles.css`, `index.html` — app behavior, styling, and page layout.

## Before sharing the link

Preview on a phone and computer. If videos look too large, shorten or compress them before importing. Commit or upload the complete project folder, including `assets/user-media/` and `data/user-media.js`; the gallery needs both to show your memories. Set the repository's GitHub Pages source to the branch and folder where `index.html` lives.

The **Remove this memory from my view** button hides that memory only in the browser where it was clicked. To remove it for everyone on the shared site, update the project collection and publish the updated files again.
