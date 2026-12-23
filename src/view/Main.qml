import QtQuick
import JobCrush

// Main
//
// The application window: the navigation sidebar on the left, the current
// page on the right. All viewmodels arrive from the composition root
// (main.cpp) via initial properties — the view layer creates none of them.
//
// Pages never talk to each other (no crosstalk law): navigation wishes are
// signalled up to here, and this window switches pages.
Window {
    id: applicationWindow

    // Injected by main.cpp.
    required property BrainChatConversationViewModel brainChatConversationViewModel
    required property JobPipelineBoardViewModel jobPipelineBoardViewModel
    required property AiCredentialRosterViewModel aiCredentialRosterViewModel
    required property AppPreferencesViewModel appPreferencesViewModel
    required property SelectedBrainConnectionViewModel selectedBrainConnectionViewModel
    required property DiscoveredJobListViewModel discoveredJobListViewModel
    required property JobSourceRosterViewModel jobSourceRosterViewModel
    required property FollowedEmployerListViewModel followedEmployerListViewModel
    required property JobSearchProfileViewModel jobSearchProfileViewModel
    required property ProfessionalDocumentListViewModel professionalDocumentListViewModel
    required property WorkExperienceListViewModel workExperienceListViewModel
    required property EducationListViewModel educationListViewModel
    required property StagedJobListViewModel stagedJobListViewModel
    required property StagingPacketViewModel stagingPacketViewModel
    required property JobSearchStatsViewModel jobSearchStatsViewModel
    required property ActiveJobsFolderViewModel activeJobsFolderViewModel
    required property AiAppConnectionViewModel aiAppConnectionViewModel

    width: 1280
    height: 800
    visible: true
    title: qsTr("Job Crush")
    color: JobCrushTheme.appBackgroundColor

    // The theme singleton follows the preference, instantly.
    Binding {
        target: JobCrushTheme
        property: "activeThemeName"
        value: applicationWindow.appPreferencesViewModel.boardThemeName
    }

    // Which page is showing. Brain Chat is home rather than the board: on a
    // first run the board is empty, and an empty board is a worse greeting
    // than something that can talk back.
    property string currentPageName: "brainChat"

    NavigationSidebar {
        id: navigationSidebar
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        currentPageName: applicationWindow.currentPageName
        onPageRequested: function(pageName) {
            applicationWindow.currentPageName = pageName
        }
    }

    Rectangle {
        width: 1
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        color: JobCrushTheme.hairlineBorderColor
    }

    JobPipelinesPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "pipelines"
        jobPipelineBoardViewModel: applicationWindow.jobPipelineBoardViewModel
    }

    BrainChatPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "brainChat"
        conversationViewModel: applicationWindow.brainChatConversationViewModel
        brainConnectionViewModel: applicationWindow.selectedBrainConnectionViewModel
        preferencesViewModel: applicationWindow.appPreferencesViewModel
        onSettingsRequested: applicationWindow.currentPageName = "settings"
    }

    DiscoveriesPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "discoveries"
        discoveredJobListViewModel: applicationWindow.discoveredJobListViewModel
        jobSourceRosterViewModel: applicationWindow.jobSourceRosterViewModel
        onSettingsRequested: applicationWindow.currentPageName = "settings"
    }

    ProDocsPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "proDocs"
        professionalDocumentListViewModel: applicationWindow.professionalDocumentListViewModel
        workExperienceListViewModel: applicationWindow.workExperienceListViewModel
        educationListViewModel: applicationWindow.educationListViewModel
    }

    StagingPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "staging"
        stagedJobListViewModel: applicationWindow.stagedJobListViewModel
        stagingPacketViewModel: applicationWindow.stagingPacketViewModel
    }

    StatsPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "stats"
        jobSearchStatsViewModel: applicationWindow.jobSearchStatsViewModel

        // Recount when the page is opened, not on a timer. The numbers
        // cannot change while somebody is looking at another screen, and a
        // dashboard that recomputes itself every few seconds is a dashboard
        // burning battery to tell you nothing new.
        onVisibleChanged: if (visible) jobSearchStatsViewModel.refresh()
    }

    // ------------------------------------------------------------------
    // The drop basket
    //
    // Deliberately on the window rather than on ProDocs. Moonlight tells
    // people to drop their resume "right here", and that has to be true from
    // whatever screen they happen to be looking at — the one time someone
    // drops a file on the chat and nothing happens, they conclude the whole
    // feature is broken and never try again.
    // ------------------------------------------------------------------
    DropArea {
        id: documentDropArea

        anchors.fill: parent

        // FILES ONLY, by KEY. Not a detail — a bug that cost real time.
        //
        // A DropArea filling the window accepts EVERY drag, including the
        // app's own. Dragging a card between columns on the Job Pipelines
        // board raised this basket over the whole window, dimmed the board the
        // user was aiming at, and swallowed the drop — so cards refused to
        // move, with no error and nothing in a log.
        //
        // Refusing the drag in onEntered is NOT enough: containsDrag still
        // goes true and the basket still flashes up. Keys are the mechanism
        // that works. "text/uri-list" is the MIME type a file drag from the
        // desktop carries, and Job Crush's own board cards carry
        // "jobCrushBoardCard" — so neither can ever be mistaken for the other.
        keys: ["text/uri-list"]

        // Hands every dropped file to ProDocs as a plain string URL. The
        // viewmodel decides what to keep and says what it did.
        onDropped: function(dropEvent) {
            if (!dropEvent.hasUrls) {
                return
            }
            let droppedFileUrls = []
            for (let urlIndex = 0; urlIndex < dropEvent.urls.length; ++urlIndex) {
                droppedFileUrls.push(dropEvent.urls[urlIndex].toString())
            }
            applicationWindow.professionalDocumentListViewModel
                .acceptDroppedFiles(droppedFileUrls)
        }
    }

    // The basket itself: only on screen while something is actually being
    // dragged over the window, so it is never in the way.
    Rectangle {
        anchors.fill: parent
        visible: documentDropArea.containsDrag
        color: JobCrushTheme.appBackgroundColor
        opacity: 0.94
        z: 900

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(520, parent.width - 80)
            height: dropBasketColumn.implicitHeight + 64
            radius: 16
            color: JobCrushTheme.panelBackgroundColor
            border.color: JobCrushTheme.accentColor
            border.width: 3

            Column {
                id: dropBasketColumn
                anchors.centerIn: parent
                width: parent.width - 64
                spacing: 10

                Text {
                    width: parent.width
                    text: "Drop it right here"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.titleFontSize
                    font.weight: Font.Bold
                    horizontalAlignment: Text.AlignHCenter
                }

                Text {
                    width: parent.width
                    text: "Job Crush will file it under ProDocs and read what it can. "
                          + "It keeps its own copy — yours stays exactly where it is."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }

                Text {
                    width: parent.width
                    text: "Resumes, cover letters, transcripts, certificates, pictures"
                    color: JobCrushTheme.mutedTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }

    // What ProDocs last did, in the app's own words — a file dropped, or a
    // copy saved out — including the parts that are bad news. It waits to be
    // dismissed rather than fading: "that PDF is a scan and has no text in it"
    // is a sentence a timer must not be allowed to take away, and
    // a path to a file the user is about to go and open is another.
    Rectangle {
        id: dropOutcomeNotice

        readonly property string outcomeText:
            applicationWindow.professionalDocumentListViewModel.lastProDocsOutcomeText

        property bool dismissed: false

        onOutcomeTextChanged: dismissed = false

        visible: outcomeText.length > 0 && !dismissed
        z: 880

        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(680, parent.width - 80)
        height: dropOutcomeLabel.implicitHeight + 28
        radius: 10
        color: JobCrushTheme.cardBackgroundColor
        border.color: JobCrushTheme.accentColor
        border.width: 1

        Text {
            id: dropOutcomeLabel
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.right: dropOutcomeDismissLabel.left
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: dropOutcomeNotice.outcomeText
            color: JobCrushTheme.primaryTextColor
            font.pixelSize: JobCrushTheme.smallFontSize
            wrapMode: Text.Wrap
        }

        Text {
            id: dropOutcomeDismissLabel
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            text: "×"
            color: JobCrushTheme.mutedTextColor
            font.pixelSize: JobCrushTheme.titleFontSize

            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                cursorShape: Qt.PointingHandCursor
                onClicked: dropOutcomeNotice.dismissed = true
            }
        }
    }

    SettingsPage {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: navigationSidebar.right
        anchors.leftMargin: 1
        anchors.right: parent.right
        visible: applicationWindow.currentPageName === "settings"
        credentialRosterViewModel: applicationWindow.aiCredentialRosterViewModel
        preferencesViewModel: applicationWindow.appPreferencesViewModel
        brainConnectionViewModel: applicationWindow.selectedBrainConnectionViewModel
        jobSourceRosterViewModel: applicationWindow.jobSourceRosterViewModel
        followedEmployerListViewModel: applicationWindow.followedEmployerListViewModel
        jobSearchProfileViewModel: applicationWindow.jobSearchProfileViewModel
        activeJobsFolderViewModel: applicationWindow.activeJobsFolderViewModel
        aiAppConnectionViewModel: applicationWindow.aiAppConnectionViewModel
    }

    // The day the user gets hired. Drawn over everything else.
    JobCrushedCelebration {
        id: jobCrushedCelebration
        anchors.fill: parent
        z: 1000
    }

    // A test button for the "Job crushed" moment until the board has a
    // Crushed column to set it off: Ctrl+Shift+J.
    Shortcut {
        sequence: "Ctrl+Shift+J"
        onActivated: jobCrushedCelebration.play()
    }
}
