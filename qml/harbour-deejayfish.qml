// SPDX-License-Identifier: AGPL-3.0-only
import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"
import "components/Locale.js" as I18n

ApplicationWindow {
    id: window

    // The same queue serves cold launches and links sent to an open window.
    Timer {
        interval: 50
        repeat: false
        running: linkBridge.pendingUrl.length > 0 && !pageStack.busy &&
                 !!pageStack.currentPage && pageStack.currentPage.status === PageStatus.Active
        onTriggered: {
            if (pageStack.busy || !pageStack.currentPage)
                return
            var url = linkBridge.takePending()
            if (!url.length)
                return

            var pendingPage = pageStack.find(function(page) {
                return page.objectName === "deezerLinkPage" && page.externalRequest
            })
            if (pendingPage)
                pendingPage.presentExternal(url)
            else
                pageStack.push(Qt.resolvedUrl("pages/LinkPage.qml"), { initialUrl: url, externalRequest: true })
        }
    }

    // The car screen (Sailplay) shows its folder titles in the interface
    // language, from the same catalogue as the phone pages.
    function publishCarLabels() {
        var keys = ["Playlists", "Albums", "Songs", "Downloads", "Radio", "Search", "No results"], labels = {}
        for (var i = 0; i < keys.length; i++)
            labels[keys[i]] = I18n.t(engine.uiLanguage, keys[i])
        sailplay.setLabels(labels)
    }
    Component.onCompleted: publishCarLabels()
    Connections { target: engine; onSettingsChanged: window.publishCarLabels() }

    initialPage: Component { HomePage {} }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations
    defaultPageCutoutMode: CutoutMode.AvoidLandscapeCutout
}
