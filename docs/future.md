# Future extensions

Ideas we've found while building `present` and deliberately put off. Each
entry says what it is, why it was deferred, and where it would hook in. Add to
this list as you discover more; move an item out when it's being worked on.

## Live capture

### Live video for remote viewers
Audience browsers currently get a still of a slide's live capture when the
slide loads and then once per second (`CaptureManager::snapshot` →
`RemoteServer::setCaptureImage` → `/api/capture.jpg`). Real streaming (e.g.
WebRTC, or MJPEG/fragmented MP4 over HTTP) would make demos watchable on phones.
*Deferred:* much larger scope (encoding, bandwidth, latency); stills cover
"follow along" use.

### Wayland support for window and region capture
On Wayland, apps can't list or grab other apps' windows, and
`QScreen::grabWindow()` (used for the region-selection screenshot) returns
nothing. Capture there has to go through xdg-desktop-portal's ScreenCast API,
where the desktop shows its own source picker. Screen capture may work via Qt's
portal support depending on the Qt version; window listing and region selection
won't. *Deferred:* needs a portal-based path (QtDBus + PipeWire) and a
different UX, since the OS owns the picker.

### Drop the X11 multi-monitor capture workaround
With one X11 screen spanning several monitors, Qt 6.12's `QScreenCapture`
delivers the whole virtual desktop for the primary monitor and fails ("Cannot
get window attributes") for the others. `CaptureManager` works around it by
falling back to the primary monitor and cropping the wanted monitor out of the
desktop frame (`core::screenAreaInFrame`). Costs: every screen capture grabs
the full desktop. When a Qt release fixes this, the workaround becomes inert
(frames will match the monitor's size), but should be removed and the upstream
fix noted. Worth checking Qt's bug tracker and reporting it if it's not there.

### Multiple capture elements per slide, free placement and sizing
A slide has at most one capture element. Its placement (`bounds`, as fractions
of the page) can only be set in code. It should become a general slide element
(alongside images, video and shapes) that can be moved and resized in the
editor, once the slide element model exists.

### Capture in slide thumbnails / presenter view
Only the current slide shows a live capture (one capture session is shared by
the editor canvas and the full-screen show). Thumbnails and a future presenter
view would show stale or placeholder content.

### Persisting capture sources in saved decks
`ScreenCapture` stores a description (screen name, window title, region) and is
matched again whenever the slide is shown. Once decks are saved to disk, the
same description is what gets saved; consider also storing the application
name to improve matching.

## Video

### Video for remote viewers
Audience browsers don't show a slide's video at all yet. The simplest first
step is a still of the current frame, like live capture's.

### Links to video pages (YouTube etc.)
`QMediaPlayer` plays media URLs only, not web pages. Resolving a page link to
its stream (e.g. with `yt-dlp`) would allow pasting a YouTube link. *Deferred:*
an external tool dependency, and each site's terms of use apply.

## Platform

### macOS screen-recording permission UX
macOS requires the Screen Recording permission, asks the user once, and only
remembers the answer for a consistently signed app bundle. Needs: code signing
in packaging, and a clear in-app message when permission is denied.

## Project

### Packaging and installers
Per-platform installers (e.g. MSI / DMG / AppImage or Flatpak) and release
builds in CI.
