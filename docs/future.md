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

## Web pages and Compiler Explorer

### One page load for both views
The editor canvas and the show are separate QML engines, so each loads the
web page, and what's typed in one isn't in the other. Options: render the
page once (a shared `QWebEngineProfile` and page, drawn into both), or
unload the editor's copy while the show is up.

### Preload and keep alive
Load the next slide's page in the background before it's reached, and keep
loaded pages alive across slides, so a heavy page like Compiler Explorer is
ready the moment it's shown.

### Native Compiler Explorer rendering
Compiler Explorer has a REST API (`/api/shortlinkinfo/<id>`, `/api/compiler/
<id>/compile`). present could fetch the source and the output and draw them
with its own `CodeView`: code highlighting, steps and template fonts, with no
browser and no network at show time (cache the results). The web page would
stay as the interactive option.

### Steps for web pages
Per-step actions on a page: go to another URL, scroll, zoom, or run a small
script (for Compiler Explorer, change the compiler or the flags), using the
"hold last state" rule.

### Embed mode and layout
Compiler Explorer has an embed view (`/e#...`) without its site header.
Hiding the header, or choosing which panes show, would give more room to the
code. A per-page CSS hook would generalise this.

### Web pages for remote viewers
Audience browsers could get the link itself, or a still like captures.

## PDF documents

### Highlights on a PDF page
Draw a box or a marker over part of a page at a step (a sentence of the
wording, a row of a poll table), reusing the region syntax:
`3 top ! .1,.42,.8,.05`. Dim the rest, as code listings do.

### Find text instead of coordinates
Regions are fractions of the page, found by eye. Qt PDF can search
(`PdfSearchModel`), so a part could name text instead, e.g.
`11 "9.2 Observations"`, and scroll to it. This is like the code-anchor idea
for listings, and survives a new revision of the paper.

### Interactive PDFs
Scroll, zoom and turn pages by hand during the show (wheel and drag), like
web pages, with the same keyboard hand-off.

### Papers by number
`wg21.link/p2971r3` (or just "P2971R3") could resolve to the paper's URL,
and "P2971" to its latest revision.

### Refreshing the download cache
A cached copy is used forever. Add a way to fetch again (a menu item, or
re-check URLs that aren't revision-numbered), and to clear the cache.

### PDFs for remote viewers
Audience browsers could get the page as a still, like captures.

## Chapters

Chapters and the footer's progress bar are in place (`core/Chapter.h`,
`Footer::chapterBar`). Next:
- **Chapter colour in the editor**: the Chapter box sets the title only.
  A colour button beside it would set `Chapter::color`; a deck settings
  dialog would edit the palette (`Presentation::chapterColors()`).
- **Chapters in the slide list**: a coloured stripe or a group header per
  chapter in the Slides dock, matching the bar.
- **An agenda slide**: a template decoration that lists the deck's chapters
  in their colours, marking the current one. The same data would allow a
  "chapter title" slide generated per chapter.
- **Ending a chapter without starting another**: e.g. a closing Q&A
  section in no chapter. Would need an explicit "no chapter from here"
  marker on `Slide`.
- **More progress styles**: segments per slide, a deck-wide bar showing
  every chapter's colour in proportion, or a vertical bar. Each would be a
  `ChapterBar` option, drawn in `SlideView.qml`.
- **Remote viewers**: audience browsers don't show the bar.
- **Placeholders**: `{chapterNumber}` and `{chapterCount}` ("Part 2 of 4"),
  if wanted.

### Chapter index

The chapter index (`ChapterIndex`, `ChapterIndexView.qml`) is a vertical
list that's large on the index slide and a column after. Ideas:
- **Other layouts.** The owner's examples: a matrix of pictures, text in
  circles, tabs along the top. Add a `layout` (list, tabs, grid, circles)
  with per-entry pictures (an `indexImage` on Slide, like `indexLabel`).
  Each layout needs its opening and column forms and the glide between
  them.
- **Reveal on the index slide by steps:** entries arriving one per step, as
  bullets do (it would count in `Slide::steps()`).
- **Clickable entries** in the show and the editor canvas, jumping to that
  slide (keep `focusPolicy: Qt.NoFocus`, so the show stays cancellable).
- **Visited entries** drawn differently (dimmed or ticked), for a sense of
  progress beside the chapter bar.
- **Content areas.** Elements are placed in page fractions, so the Features
  slides were moved by hand to clear the column. A template- or
  chapter-level "content area" that element bounds are relative to would
  reflow them automatically.
- **Editor UI:** the Slide panel could edit `indexLabel` and turn a
  chapter's index on, with its look in a deck style.
- **Remote viewers** don't get it yet (they get no templates).

## Steps

### Steps for other slide elements
Code listings and bulleted lists have steps so far. A video starting or
pausing, a live capture appearing or switching source, and an element fading
in or out all fit the same model: the element lists states
tagged with the author's step numbers, `Slide::steps()` gathers them, and the
element shows `stateAt(states, navigator.step())` (`core/Steps.h`). Each needs
its states added to its struct and `Slide::steps()` taught about them.

### Steps for remote viewers
Audience browsers get the slide, but not its step, so they don't see code
highlights move or bullets arrive. `SlideState` would need the step, and the
viewer the listing and the bullets.

## Transitions

`core/Transition.h` describes how something arrives: a kind (none, fade,
slide in from left/right/top/bottom, typed in), a duration, a delay, and a
typing speed. Bullets use it today; the ideas below reuse it.

### Slide transitions: what's next
Fade and slide-in from each edge play when moving forward (`SlideView.qml`,
`SlideTemplate::transition`, `Slide::entranceTransition`). Next:
- **Going back**: cuts today. Could play the reverse (the current slide
  sliding back out to reveal the previous one).
- **Push**: the old slide moves out as the new one moves in, rather than
  being covered. Needs the snapshot drawn on a moving item too.
- **Timing in the editor**: the Transition box sets only the kind; duration
  and delay are set in code.
- **Remote viewers**: audience browsers cut between slides.
- **Exit transitions**: split is set on the slide being uncovered, though
  it's really the curtain slide that opens. A `SlideTemplate::exitTransition`
  would let the "curtain" template open itself whatever slide follows. The
  rule would be that the next slide's own entrance wins, else the leaving
  slide's exit.
- **More split options**: a vertical split (top and bottom halves), halves
  that fade as they go, or curtains that gather (squeeze toward the edges
  rather than slide). The last one would be a `ShaderEffect` with a small
  shader rather than a translate.
- **Preload the next slide's pictures**: background images load
  asynchronously, so a slide that fades in can start before its picture is
  ready. Its template background colour shows until then (the curtain uses
  a deep red for this). A hidden `Image` for the next slide's background,
  using a `navigator.nextLook`, would warm the pixmap cache.
- **Cost**: the live snapshot re-renders the page offscreen whenever it
  changes (e.g. every video frame). Fine so far; if it ever isn't, freeze it
  between moves and grab the page just before navigating instead.

### More transition kinds
Zoom (scale up from a point), wipe (a clip rect that grows), blur in, drop in
with a bounce (an easing curve per transition), and per-word typing. Each is a
new `Transition::Kind`, a short name for the `[kind]` brackets, and a case in
the QML that plays it. Exits (a bullet leaving or dimming once the next one
arrives, like code-line dimming) would be a second `Transition` per element.

### Transitions on other elements
Pictures, videos, code listings and template text boxes could appear at a step
with a transition, once they have steps (see "Steps for other slide elements").

## Bulleted lists

### Editing bullets in the editor
Bulleted lists are only made in code (`bullets()` takes the short form:
one per line, indent for levels, `[step kind]` brackets). The Slide panel
could edit that short form in a text box, like the body.

### Numbered lists
`BulletList::markers` holds marker strings per level; numbers ("1.", "a)")
would need a marker that counts.

### Image displays: what's next
A bullet's `| image:` picture shows in the slide's `ImageDisplay`. Ideas:
- **Editor UI**: add or move a display, and pick a bullet's picture,
  from the Slide panel. Today both are set in code only.
- **Video or a live capture per bullet**: a `| video:` field, played in the
  display. This would reuse `VideoClip.qml`, with one player per display.
- **Captions**: a `| caption:` field drawn under the picture.
- **Per-bullet transition for its picture**: e.g. `| image: x.png left`.
  Today the display's `change` transition is used for every picture.
- **Clearing**: `| image: none` to empty the display at a bullet. Today a
  bullet without a picture keeps the one before.
- **Remote viewers**: audience browsers don't show displays.

## Impact lists

Impact lists, item templates and transition sounds are in place
(`core/ImpactList.h`, `core/ItemTemplate.h`, `media/SoundEffects`). Next:
- **Editing in the app**: the short form in a text box, as for bullets, and
  dragging an item to set its position (and a handle to turn it).
- **Item templates per platform**: comment cards styled after where the
  comments came from, kept as a small library of item templates. An
  "avatar" picture field already works (`Picture{.location = QUrl("{avatar}")}`).
- **Cards that grow with their text**: today a card is a fixed size and its
  text shrinks to fit; a long comment would rather make the card taller.
  Needs the text measured in QML and the height fed back to the layout.
- **Importing comments**: a CSV or JSON file of comments (author, text,
  likes, ...) turned into items, so a talk can show real feedback without
  retyping it.
- **Exits**: items leaving (all at once, or swept away) at a later step,
  e.g. to clear the pile before the next point.
- **Scatter that avoids the title and other elements**, rather than an area
  set by hand; or a "pile" layout where each item lands near the centre on
  top of the last.
- **Sounds per item** in the short form (`[slam pop.wav]`), and a random
  pick from several sounds so ten thunks don't sound identical.
- **Remote viewers**: audience browsers don't show impact lists.

## Code listings

### Animate code between versions
Steps currently move a highlight over fixed code. Animating between two
versions of the code (lines sliding to their new places, new ones fading in;
Keynote's Magic Move, Code Hike, Slidev's `magic-move`) would show a change
being made. Needs a line diff between the versions and per-line animation in
`CodeView.qml`. *Deferred:* the steps model and fades come first.

### Code anchors
Highlights and hidden sections name lines by number (`"1: 23-24 | 3: 27-34"`),
which breaks as soon as the file is edited above them. Code anchors would be
comments in the code itself that a highlight or hidden section names instead:

```cpp
// @present begin loop
for (State const& state : states)
{
    ...
}
// @present end loop
```

with a spec like `highlights(u"1: @loop | 3: 27-34")` mixing anchors and
line numbers. Anchor comments are stripped from the code before it is shown
and before line numbers are counted, so the audience never sees them and the
displayed numbers match the code they do see. Points to settle: the marker
syntax (one that works in any language's comment, e.g. `@present`), a
single-line form (`// @present line name` on the line before), anchors in
remote files, and what to do with an anchor that isn't found (warn, and
highlight nothing). Hooks in at `CodeListingModel::reload()` (strip and
collect anchors after `splitLines`) and the spec parsers in
`core/LineRange` and `core/SourceCode`.

### KSyntaxHighlighting as a highlighting backend
Our highlighter (`core/SyntaxHighlighter`) knows a handful of languages. KDE's
KSyntaxHighlighting (a Qt library, MIT) has definitions for hundreds and
handles nesting properly. It could fill the same `highlight()` interface, with
its token styles mapped to `TokenKind`. *Deferred:* another dependency to
build on every platform; ours covers the languages in our talks.

### Slide templates: what's next
Templates (`core/SlideTemplate.h`) are defined in C++ for now. Next steps:
- **Saved with the deck**, in the deck file format, once there is one.
- **An editor** for templates: pick fonts and colours, drag boxes and
  decorations on a template "master" page.
- **Based on another template**: name a parent and override only what
  differs. Today a variant is a copy changed in C++ (see "code" in main.cpp).
- **Per-slide overrides**: e.g. hide the footer or a decoration on one slide
  without a template of its own.
- **Default element placement**: where a new capture, video or code listing
  goes, per template, instead of each element's built-in default.
- **More body layouts**: two columns, bullets with their own style, quotes.
- **Code listing style per template** (see "Deck styles" below), so a dark
  template gets a dark code theme.
- **Remote viewers**: audience browsers draw title and body without the
  template; the template (or a picture of the slide) needs sending too.

### Branding: what's next
The deck's logo and sponsors (`core/Branding.h`) are set in C++ for now.
- **Editing in the app**: a deck settings dialog to pick the logo and add,
  remove and reorder sponsors (name + logo file).
- **Saved with the deck**, logos copied into or referenced from the deck
  file, once there is one.
- **Sponsor tiers**: e.g. "Gold" sponsors in a bigger row above the rest; a
  `tier` on `Sponsor` and a tier filter on the `Sponsors` decoration.
- **Many sponsors**: wrap onto more rows instead of shrinking every logo.
- **A closing "Thanks to our sponsors" slide**: a template with a large
  `Sponsors` area already does it; worth a demo.
- **Notice (`Branding::notice`)**:
  - A QR code for a link in the notice, so people in the room can scan it.
    This would be a `QrCode` decoration that reads a URL from the notice or
    from its own field. It needs a small encoder in core, or a dependency.
  - Make links in the notice clickable for remote viewers, and show the
    notice on their page. Today they get only the title and body.
  - Edit it in the editor, with the logo and sponsors.

### Deck styles
The look of code listings is in one QML singleton, `CodeStyle.qml` (colours,
dimming, animation), and token colours in `code::CodeTheme`. Qt Style Sheets
only style Qt Widgets, not Qt Quick, so a deck-wide style would need its own
format (CSS-like or JSON) that a loader writes into `CodeStyle` and its
siblings for titles, bodies and so on, and saved with the deck.

### Authentication for remote code
`CodeLoader` fetches http(s) URLs without credentials. Private repositories
need tokens (e.g. a GitHub token in the OS keychain), added per host.

## Show input recordings

Recording and replay of the show's input are in place (`core/InputRecording.h`,
`app/InputRecorder`, `app/InputReplayer`). Ideas from building them:
- **Replay speed**: play at 2x to check a long rehearsal quickly, or step
  event by event when chasing a bug.
- **Replay into another instance**: today replay runs inside the app (menu
  or `--replay` at launch). Driving an already-running present from outside
  would need a local socket (`QLocalServer`) that accepts a file to replay.
- **Timing reports**: the `navigated` lines already say how long each slide
  and step was up; a rehearsal summary ("slide 4: 3 min 10 s") is a short
  step from there.
- **Smaller files**: every hover move is kept (roughly 6 KB a second while
  the mouse moves). Thinning moves to ~60 a second, or only while a button is
  held, would shrink long talks.
- **Editor input**: only the show window is recorded. Clicks in the editor
  (e.g. jumping to a slide in the list) aren't, though their `navigated`
  lines are.
- **Slide times for video chapters** (`-slides.csv`): times count from the
  show starting. A screen recording that started earlier needs that
  offset; a "video started at" setting (or a hotkey pressed when the
  recording starts) could shift every row. Other options: a chapter column,
  or rows only where a chapter starts (`Presentation::chapterAt`), which
  would map straight onto YouTube chapters.
- **Video and capture state**: replay re-creates input, not media. A video's
  position and a live capture's content will differ from the original run.

## Presenting to a video meeting from one screen

Asked: show the slides to Zoom, Meet or Teams while the one physical
screen shows the editor and speaker notes. **Built so far:** the windowed
show (Show > Start Slide Show in a Window, Shift+F5, `--window`): share that
window and keep the editor in front, stepping the show from the editor.
Other ways, not built yet:
- **A virtual monitor.** A display driver makes the OS believe a second
  monitor is attached, though nothing shows it. The show goes full screen
  there and the meeting shares that "screen", the cleanest result (a full
  screen share, nothing for the presenter to look at).
  - Windows: an Indirect Display (IddCx) driver, e.g. the open-source
    "Virtual Display Driver" or Parsec VDD. macOS: apps such as
    BetterDisplay (private `CGVirtualDisplay` API). Linux: an `xrandr`
    virtual output or the Xorg dummy driver on X11; a headless output on
    some Wayland compositors (Sway).
  - **Don't write our own driver:** drivers need Microsoft's signature
    (an EV certificate and attestation signing) and are kernel-adjacent C.
    Use one the user installed, and document installing it in
    docs/virtual-devices.md.
  - What present needs: F5 already prefers a screen other than the
    editor's (`MainWindow::showSlideShow`), so a virtual monitor is picked
    on its own when there's one other screen. Beyond that, a "Show on"
    choice (Automatic / each screen), remembered by screen name in
    Preferences; hide the cursor over the show, since a pointer lost on
    an invisible screen is confusing; and the editor-side Next/Previous
    and End Slide Show that the windowed show already added.
- **Slides through the virtual camera.** Render `SlideView` offscreen
  (`QQuickRenderControl`, or grab the show window) into the "present"
  virtual camera (`media/VirtualCamera`, Windows 11 today). No new driver,
  but meetings treat a camera as a person's tile: lower resolution, heavier
  compression and a smaller layout than a screen share. Best as a
  fallback, or for a picture-in-picture of slides beside the speaker.
- **Windowed show: what's next.**
  - Keep it drawn while minimised. Qt stops rendering a window that isn't
    exposed, so a minimised show freezes in the meeting; for now the
    status bar warns. Rendering offscreen (as above) would avoid it.
  - A fixed output size (e.g. exactly 1920×1080 client area whatever the
    display scaling), so the shared picture is sharp and 16:9 with no
    letterbox.
  - A "presenter view" in the editor: current and next slide, a timer,
    and the notes, laid out for presenting rather than editing.

## Preferences

`core::Preferences` keeps the mixer's devices and levels, the recording
toggle, the windowed show's place and size, and the editor window's
geometry and docks. Candidates to add:
- **Camera**: once a slide can show a webcam (a `QCamera` source beside
  screen capture), remember the chosen camera as a `PreferredDevice`, the
  same way as the microphone.
- **Show screen**: which monitor the show opens on, matched by screen name
  like capture sources.
- **Recent decks** and the last folder used, once decks are saved to disk.
- **A Preferences dialog** to see and reset these in one place; for now
  they're set where they're used.

## Platform

### macOS screen-recording permission UX
macOS requires the Screen Recording permission, asks the user once, and only
remembers the answer for a consistently signed app bundle. Needs: code signing
in packaging, and a clear in-app message when permission is denied.

## Project

### Packaging and installers
Per-platform installers (e.g. MSI / DMG / AppImage or Flatpak) and release
builds in CI.
