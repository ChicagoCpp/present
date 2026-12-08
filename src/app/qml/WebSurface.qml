import QtQuick
import QtWebEngine

// The browser for WebPageView: a Qt WebEngine view of page.url at page.zoom.
// Built only when Qt has WebEngine (src/app/CMakeLists.txt).
WebEngineView {
    id: view

    // A map from navigator.webPages (see present::core::toVariant(WebPage)).
    property var page: ({})
    // SlideView looks for this up the focus chain, to know when the page has
    // the keyboard (see SlideView.webHasKeyboard).
    readonly property bool isWebSurface: true

    // Load only when the address changes: the navigator's maps are rebuilt at
    // every step, and setting the same URL again would reload the page.
    readonly property string wanted: page.url || ""
    onWantedChanged: load()
    Component.onCompleted: load()
    function load() {
        if (wanted && url.toString() !== wanted)
            url = wanted
    }

    zoomFactor: page.zoom || 1
    // Chromium resets the zoom when a page loads; put ours back.
    onLoadingChanged: if (!view.loading) zoomFactor = page.zoom || 1

    // The page's own script errors, to the console: a page that half works
    // on a slide is otherwise hard to diagnose.
    onJavaScriptConsoleMessage: (level, message, lineNumber, sourceId) => {
        if (level === WebEngineView.ErrorMessageLevel)
            console.warn("web page:", message, "(" + sourceId + ":" + lineNumber + ")")
    }

    // Off: a picture of the page that clicks and keys pass by.
    enabled: page.interactive !== false
    // A page loading mustn't take the keyboard from the show (Esc must
    // always end it); the presenter clicks into the page to type.
    settings.focusOnNavigationEnabled: false
}
