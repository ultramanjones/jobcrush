import QtQuick
import QtQuick.Dialogs
import JobCrush

// SettingsPage
//
// The Settings page. From top to bottom it holds:
//   - the banner that says which AI brain is live right now
//   - the AIBrain keys: one key slot per provider, and the box that picks
//     which provider answers
//   - the soul folder, where the agent's text files live
//   - the Active Jobs folder, AI Buddy Mode, and the switch that lets AI
//     apps on this computer work the board
//   - JobScout: which job sites are watched, the companies being watched,
//     and what the user is looking for
//   - the theme chips and the tips switch
//
// Every setting applies the moment it changes. There is no Apply or OK
// button anywhere on this page.
//
// Pure view. Each section binds to its own viewmodel, passed in from Main.
Rectangle {
    id: settingsPage

    // Injected from Main.
    property AiCredentialRosterViewModel credentialRosterViewModel
    property AppPreferencesViewModel preferencesViewModel
    property SelectedBrainConnectionViewModel brainConnectionViewModel
    property JobSourceRosterViewModel jobSourceRosterViewModel
    property FollowedEmployerListViewModel followedEmployerListViewModel
    property JobSearchProfileViewModel jobSearchProfileViewModel
    property ActiveJobsFolderViewModel activeJobsFolderViewModel
    property AiAppConnectionViewModel aiAppConnectionViewModel

    color: JobCrushTheme.appBackgroundColor

    // Opening Settings is one of the KEY MOMENTS a connection check exists
    // for. A cached result answers instantly; only a real change (new key,
    // different brain) costs a request. Job Crush never polls a vendor.
    onVisibleChanged: {
        if (visible) {
            brainConnectionViewModel.checkConnectionNow()
        }
    }

    Flickable {
        id: settingsFlickable

        anchors.fill: parent
        anchors.rightMargin: 18
        contentWidth: width
        contentHeight: settingsColumn.implicitHeight + 64
        clip: true

        // Same doubled wheel step as Discoveries, so scrolling feels the same
        // everywhere in the app.
        WheelHandler {
            readonly property real pixelsPerNotch: 120
            readonly property real speedMultiplier: 2.0

            // Qt reports one click of a mouse wheel as an angleDelta of 120.
            // That is Qt's unit (eighths of a degree), not pixels.
            readonly property real angleDeltaPerNotch: 120

            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad

            // The steps:
            //  1. Work out how far the page can scroll. If it all fits,
            //     do nothing.
            //  2. Turn the wheel's angleDelta into notches, then into
            //     pixels, then double it. Wheel up is a positive delta, and
            //     it moves the page up, so the result is subtracted.
            //  3. Clamp the new contentY between the top and the bottom of
            //     the page, so the wheel cannot scroll past either end.
            onWheel: function(wheelEvent) {
                const scrollableDistance = Math.max(
                    0, settingsFlickable.contentHeight - settingsFlickable.height)
                if (scrollableDistance <= 0) {
                    return
                }
                const requestedContentY = settingsFlickable.contentY
                    - (wheelEvent.angleDelta.y / angleDeltaPerNotch)
                      * pixelsPerNotch * speedMultiplier
                settingsFlickable.contentY = Math.max(
                    settingsFlickable.originY,
                    Math.min(settingsFlickable.originY + scrollableDistance,
                             requestedContentY))
            }
        }

        Column {
            id: settingsColumn
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 28
            spacing: 32

            // ==========================================================
            // The loudest thing on the page: which brain is live.
            // The positive color (green in most themes) means a real request
            // just came back from the vendor. It is never a guess, and never
            // a leftover from the last launch.
            // ==========================================================
            Rectangle {
                width: parent.width
                height: activeBrainBannerColumn.implicitHeight + 28
                radius: 10
                color: JobCrushTheme.panelBackgroundColor
                border.width: 1
                border.color: settingsPage.brainConnectionViewModel.brainIsConnectedAndActive
                    ? JobCrushTheme.positiveColor
                    : JobCrushTheme.hairlineBorderColor

                // A stripe of the same truth, for anyone reading shape before
                // words.
                Rectangle {
                    width: 4
                    height: parent.height - 20
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    radius: 2
                    color: settingsPage.brainConnectionViewModel.brainIsConnectedAndActive
                        ? JobCrushTheme.positiveColor
                        : JobCrushTheme.noticeTextColor
                }

                Column {
                    id: activeBrainBannerColumn
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 28
                    anchors.right: parent.right
                    anchors.rightMargin: 20
                    spacing: 5

                    Text {
                        id: activeBrainBannerLabel
                        width: parent.width
                        text: settingsPage.brainConnectionViewModel.bannerText
                        color: settingsPage.brainConnectionViewModel.brainIsConnectedAndActive
                            ? JobCrushTheme.positiveColor
                            : JobCrushTheme.noticeTextColor
                        font.pixelSize: JobCrushTheme.titleFontSize
                        font.weight: Font.Bold
                        font.letterSpacing: 1.5
                        wrapMode: Text.Wrap

                        // Confirming a connection is a real wait, so the words
                        // say what is happening and breathe while it happens.
                        // (No spinner. Ever.)
                        SequentialAnimation on opacity {
                            running: settingsPage.brainConnectionViewModel.connectionIsBeingChecked
                            loops: Animation.Infinite
                            NumberAnimation { from: 1.0; to: 0.4; duration: 700 }
                            NumberAnimation { from: 0.4; to: 1.0; duration: 700 }
                            onRunningChanged: {
                                if (!running) {
                                    activeBrainBannerLabel.opacity = 1.0
                                }
                            }
                        }
                    }

                    Text {
                        width: parent.width
                        visible: text.length > 0
                        text: settingsPage.brainConnectionViewModel.statusDetailText
                        color: JobCrushTheme.secondaryTextColor
                        font.pixelSize: JobCrushTheme.smallFontSize
                        wrapMode: Text.Wrap
                    }
                }
            }

            Text {
                text: "Settings"
                color: JobCrushTheme.primaryTextColor
                font.pixelSize: JobCrushTheme.titleFontSize
                font.weight: Font.DemiBold
            }

            // ==========================================================
            // AIBrain credential roster
            // ==========================================================
            Column {
                width: parent.width
                spacing: 12

                Text {
                    text: "AIBrain — credential roster"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }

                Text {
                    width: parent.width
                    // The color word comes from the theme, not from this
                    // sentence. Hardcoded, "green" was wrong in four themes
                    // out of seven — and a UI that describes itself wrongly
                    // is worse than one that says nothing.
                    text: "Two separate things live here. The TABS pick whose key "
                          + "you're editing — a " + JobCrushTheme.positiveColorName
                          + " ● means that slot already holds "
                          + "one. The CHECKBOX picks which brain actually answers you. "
                          + "AIBrain speaks Anthropic, OpenRouter, OpenAI and Gemini "
                          + "with a key, and Ollama on your own computer with no key."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                // ---- Add a key ---------------------------------------
                Rectangle {
                    width: parent.width
                    height: addKeyColumn.implicitHeight + 32
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.color: JobCrushTheme.hairlineBorderColor
                    border.width: 1

                    Column {
                        id: addKeyColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 16
                        spacing: 12

                        // Provider tabs, each with the checkbox that IS the
                        // brain choice. The tab picks which key slot the form
                        // below edits; the checkbox picks which brain actually
                        // answers. Two jobs, two separate targets — so looking
                        // at another provider's key never switches your brain
                        // out from under you.
                        Row {
                            spacing: 18

                            Repeater {
                                model: ["anthropic", "openrouter", "openai", "gemini", "ollama"]

                                delegate: Row {
                                    id: providerEntry

                                    required property string modelData

                                    spacing: 7

                                    // Reading connectionRevision / rosterRevision makes
                                    // every binding below re-evaluate whenever anything
                                    // underneath moves.
                                    readonly property bool canBeSelected: {
                                        settingsPage.brainConnectionViewModel.connectionRevision
                                        settingsPage.credentialRosterViewModel.rosterRevision
                                        return settingsPage.brainConnectionViewModel
                                            .providerCanBeSelected(providerEntry.modelData)
                                    }
                                    readonly property bool isSelectedBrain: {
                                        settingsPage.brainConnectionViewModel.connectionRevision
                                        return settingsPage.brainConnectionViewModel
                                            .providerIsSelected(providerEntry.modelData)
                                    }
                                    readonly property bool isSelectedAndActive: {
                                        settingsPage.brainConnectionViewModel.connectionRevision
                                        return settingsPage.brainConnectionViewModel
                                            .providerIsSelectedAndActive(providerEntry.modelData)
                                    }
                                    readonly property bool slotIsFilled: {
                                        settingsPage.credentialRosterViewModel.rosterRevision
                                        return settingsPage.credentialRosterViewModel
                                            .providerHasKey(providerEntry.modelData)
                                    }
                                    readonly property bool isFocusedTab:
                                        settingsPage.newKeyProviderKindName === providerEntry.modelData

                                    // Ticked, and Job Crush is asking the vendor
                                    // right now whether the key works. The box
                                    // sits gray and breathes for exactly as long
                                    // as that question is unanswered.
                                    readonly property bool isBeingConfirmed:
                                        providerEntry.isSelectedBrain
                                        && settingsPage.brainConnectionViewModel
                                               .connectionIsBeingChecked

                                    // ---- The checkbox: the user's choice of brain ----
                                    Rectangle {
                                        id: brainChoiceBox
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 22
                                        height: 22
                                        radius: 5

                                        // Three states, in this order and no
                                        // other: gray while we are asking the
                                        // vendor, filled once the vendor has
                                        // said yes, empty otherwise. It NEVER
                                        // goes to positiveColor on the strength
                                        // of a click — only on an answer.
                                        color: providerEntry.isSelectedAndActive
                                            ? JobCrushTheme.positiveColor
                                            : (providerEntry.isBeingConfirmed
                                                   ? JobCrushTheme.pendingColor
                                                   : "transparent")
                                        border.width: 2
                                        border.color: !providerEntry.canBeSelected
                                            ? JobCrushTheme.hairlineBorderColor
                                            : (providerEntry.isBeingConfirmed
                                                   ? JobCrushTheme.pendingColor
                                                   : (providerEntry.isSelectedBrain
                                                          ? JobCrushTheme.positiveColor
                                                          : JobCrushTheme.secondaryTextColor))
                                        opacity: providerEntry.canBeSelected ? 1.0 : 0.45

                                        // The wait made visible, on the box
                                        // itself so it reads from across the
                                        // room. (No spinner. Ever.)
                                        SequentialAnimation on scale {
                                            running: providerEntry.isBeingConfirmed
                                            loops: Animation.Infinite
                                            NumberAnimation { from: 1.0; to: 0.82; duration: 520
                                                              easing.type: Easing.InOutQuad }
                                            NumberAnimation { from: 0.82; to: 1.0; duration: 520
                                                              easing.type: Easing.InOutQuad }
                                            onRunningChanged: {
                                                if (!running) {
                                                    brainChoiceBox.scale = 1.0
                                                }
                                            }
                                        }

                                        Text {
                                            id: brainChoiceTick
                                            anchors.centerIn: parent
                                            visible: providerEntry.isSelectedBrain
                                                     && !providerEntry.isBeingConfirmed
                                            text: "\u2713"
                                            color: providerEntry.isSelectedAndActive
                                                ? JobCrushTheme.onAccentTextColor : JobCrushTheme.positiveColor
                                            font.pixelSize: 15
                                            font.weight: Font.Bold

                                            // Chosen but not confirmed yet: the tick
                                            // breathes rather than sitting there
                                            // claiming to be live.
                                            SequentialAnimation on opacity {
                                                running: providerEntry.isSelectedBrain
                                                         && !providerEntry.isSelectedAndActive
                                                         && !providerEntry.isBeingConfirmed
                                                loops: Animation.Infinite
                                                NumberAnimation { from: 1.0; to: 0.3; duration: 650 }
                                                NumberAnimation { from: 0.3; to: 1.0; duration: 650 }
                                                onRunningChanged: {
                                                    if (!running) {
                                                        brainChoiceTick.opacity = 1.0
                                                    }
                                                }
                                            }
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            enabled: providerEntry.canBeSelected
                                            cursorShape: enabled
                                                ? Qt.PointingHandCursor : Qt.ArrowCursor
                                            onClicked: settingsPage.brainConnectionViewModel
                                                .setProviderSelected(providerEntry.modelData,
                                                                     !providerEntry.isSelectedBrain)
                                        }
                                    }

                                    // ---- The tab: which key slot the form edits ----
                                    Rectangle {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: providerTabLabel.implicitWidth + 24
                                        height: 30
                                        radius: 15
                                        color: providerEntry.isFocusedTab
                                            ? JobCrushTheme.cardBackgroundColor : "transparent"
                                        border.color: providerEntry.isFocusedTab
                                            ? JobCrushTheme.accentColor
                                            : (providerEntry.slotIsFilled
                                                   ? JobCrushTheme.positiveColor
                                                   : JobCrushTheme.hairlineBorderColor)
                                        // Double thickness on the focused tab. Color alone
                                        // is not enough to carry "this is the one you're
                                        // looking at" — in Grayscale there is no accent hue
                                        // to notice, so the WEIGHT of the border has to say
                                        // it too.
                                        border.width: providerEntry.isFocusedTab ? 2 : 1

                                        Text {
                                            id: providerTabLabel
                                            anchors.centerIn: parent
                                            // The dot marks a filled key slot at a glance.
                                            text: (providerEntry.slotIsFilled ? "\u25CF " : "")
                                                  + providerEntry.modelData
                                            color: providerEntry.slotIsFilled
                                                ? JobCrushTheme.positiveColor
                                                : (providerEntry.isFocusedTab
                                                       ? JobCrushTheme.primaryTextColor
                                                       : JobCrushTheme.secondaryTextColor)
                                            font.pixelSize: JobCrushTheme.smallFontSize
                                            font.weight: providerEntry.isFocusedTab
                                                ? Font.DemiBold : Font.Normal
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: settingsPage.newKeyProviderKindName
                                                = providerEntry.modelData
                                        }
                                    }
                                }
                            }
                        }

                        // Why the focused provider's checkbox is unavailable —
                        // a fact about the situation, so nobody is left
                        // wondering what they did wrong.
                        Text {
                            width: parent.width
                            readonly property string brainUnavailableReason: {
                                settingsPage.brainConnectionViewModel.connectionRevision
                                settingsPage.credentialRosterViewModel.rosterRevision
                                return settingsPage.brainConnectionViewModel
                                    .reasonProviderCannotBeSelected(
                                        settingsPage.newKeyProviderKindName)
                            }
                            visible: brainUnavailableReason.length > 0
                            text: brainUnavailableReason
                            color: JobCrushTheme.mutedTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }

                        // How much brain: Quick, Balanced or Best, for the
                        // provider whose tab is open. Each provider keeps its
                        // own choice. The vendor's real model name is shown
                        // small under it.
                        Column {
                            id: brainLevelPicker
                            width: parent.width
                            spacing: 6

                            readonly property string chosenLevelName: {
                                settingsPage.brainConnectionViewModel.brainLevelRevision
                                return settingsPage.brainConnectionViewModel
                                    .brainLevelFor(settingsPage.newKeyProviderKindName)
                            }

                            Row {
                                spacing: 8

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "How much brain:"
                                    color: JobCrushTheme.secondaryTextColor
                                    font.pixelSize: JobCrushTheme.smallFontSize
                                }

                                Repeater {
                                    model: settingsPage.brainConnectionViewModel.brainLevelNames

                                    delegate: Rectangle {
                                        id: brainLevelChoice

                                        required property string modelData
                                        readonly property bool isChosen:
                                            brainLevelPicker.chosenLevelName === modelData

                                        width: brainLevelChoiceLabel.implicitWidth + 24
                                        height: 28
                                        radius: 14
                                        color: isChosen
                                            ? JobCrushTheme.cardBackgroundColor : "transparent"
                                        border.color: isChosen
                                            ? JobCrushTheme.accentColor
                                            : JobCrushTheme.hairlineBorderColor
                                        // A thicker border on the chosen level, so it
                                        // stands out without relying on color.
                                        border.width: isChosen ? 2 : 1

                                        Text {
                                            id: brainLevelChoiceLabel
                                            anchors.centerIn: parent
                                            text: brainLevelChoice.modelData
                                            color: brainLevelChoice.isChosen
                                                ? JobCrushTheme.primaryTextColor
                                                : JobCrushTheme.secondaryTextColor
                                            font.pixelSize: JobCrushTheme.smallFontSize
                                            font.weight: brainLevelChoice.isChosen
                                                ? Font.DemiBold : Font.Normal
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: settingsPage.brainConnectionViewModel
                                                .setBrainLevelFor(settingsPage.newKeyProviderKindName,
                                                                  brainLevelChoice.modelData)
                                        }
                                    }
                                }
                            }

                            Text {
                                width: parent.width
                                text: settingsPage.brainConnectionViewModel
                                          .brainLevelExplanation(brainLevelPicker.chosenLevelName)
                                      + "  Model: "
                                      + settingsPage.brainConnectionViewModel
                                          .modelNameFor(settingsPage.newKeyProviderKindName,
                                                        brainLevelPicker.chosenLevelName)
                                textFormat: Text.PlainText
                                color: JobCrushTheme.mutedTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                                wrapMode: Text.Wrap
                            }
                        }

                        // Ollama has no key: it runs on the user's own
                        // computer. Instead of key boxes, say what to do.
                        Text {
                            width: parent.width
                            visible: !settingsPage.credentialRosterViewModel
                                         .providerNeedsKey(settingsPage.newKeyProviderKindName)
                            text: "Ollama runs AI on your own computer. It needs no key, "
                                  + "costs nothing per question, and nothing leaves your "
                                  + "computer. It is slower than the paid brains and cannot "
                                  + "search the web. To use it: install Ollama, open a "
                                  + "terminal, run  ollama pull llama3.2  once, then tick "
                                  + "the box above.  <a href=\"open\">Get Ollama</a>"
                            textFormat: Text.StyledText
                            linkColor: JobCrushTheme.accentColor
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                            onLinkActivated: settingsPage.credentialRosterViewModel
                                .openProviderKeyInstructions(settingsPage.newKeyProviderKindName)

                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.NoButton
                                cursorShape: parent.hoveredLink !== ""
                                    ? Qt.PointingHandCursor : Qt.ArrowCursor
                            }
                        }

                        // API key field. Two states:
                        //  - empty slot: a real input, type the key in
                        //  - filled slot: a row of dots in a positive-color
                        //    frame. The key is saved, but it is never shown.
                        Rectangle {
                            visible: settingsPage.credentialRosterViewModel
                                         .providerNeedsKey(settingsPage.newKeyProviderKindName)
                            width: parent.width
                            height: 40
                            radius: 8
                            color: JobCrushTheme.appBackgroundColor
                            border.color: settingsPage.selectedProviderHasKey
                                ? JobCrushTheme.positiveColor
                                : (secretKeyInput.activeFocus
                                       ? JobCrushTheme.accentColor
                                       : JobCrushTheme.hairlineBorderColor)
                            border.width: 1

                            TextInput {
                                id: secretKeyInput
                                anchors.fill: parent
                                anchors.margins: 10
                                verticalAlignment: TextInput.AlignVCenter
                                visible: !settingsPage.selectedProviderHasKey
                                color: JobCrushTheme.primaryTextColor
                                font.pixelSize: JobCrushTheme.bodyFontSize
                                echoMode: TextInput.Password
                                clip: true
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                visible: !settingsPage.selectedProviderHasKey
                                         && secretKeyInput.text.length === 0
                                         && !secretKeyInput.activeFocus
                                text: "API key"
                                color: JobCrushTheme.mutedTextColor
                                font.pixelSize: JobCrushTheme.bodyFontSize
                            }

                            // The filled-slot display.
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                visible: settingsPage.selectedProviderHasKey
                                text: "••••••••••••••••••••"
                                color: JobCrushTheme.positiveColor
                                font.pixelSize: JobCrushTheme.bodyFontSize
                                font.letterSpacing: 2
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.right: parent.right
                                anchors.rightMargin: 12
                                visible: settingsPage.selectedProviderHasKey
                                text: "key registered"
                                color: JobCrushTheme.positiveColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }
                        }

                        // Paste guardrail: if the typed/pasted key looks like
                        // it belongs to a different provider's slot, say so —
                        // masked fields hide paste mistakes, this unhides them.
                        Text {
                            readonly property string warningText:
                                settingsPage.credentialRosterViewModel.keyFormatWarning(
                                    settingsPage.newKeyProviderKindName,
                                    secretKeyInput.text)
                            visible: !settingsPage.selectedProviderHasKey
                                     && warningText.length > 0
                            width: parent.width
                            text: warningText
                            color: JobCrushTheme.noticeTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }

                        // The helping hand: opens the provider's own official
                        // page for getting a key — nobody should have to
                        // google their way in.
                        Text {
                            visible: !settingsPage.selectedProviderHasKey
                                     && settingsPage.credentialRosterViewModel
                                            .providerNeedsKey(settingsPage.newKeyProviderKindName)
                            // "an anthropic key" but "a gemini key" — the
                            // article follows the provider name's first letter.
                            // The pattern /^[aeiou]/ is true when the name
                            // starts with a lowercase vowel. Provider names
                            // are always lowercase here.
                            text: "Where to get "
                                  + (/^[aeiou]/.test(settingsPage.newKeyProviderKindName) ? "an " : "a ")
                                  + settingsPage.newKeyProviderKindName
                                  + " key.  <a href=\"open\">Open the official page</a>"
                            // StyledText, not RichText. Text.linkColor is
                            // ignored under RichText — Qt draws the link in
                            // its own hard blue instead, which is a color
                            // from outside the theme showing up on screen.
                            textFormat: Text.StyledText
                            linkColor: JobCrushTheme.accentColor
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            onLinkActivated: settingsPage.credentialRosterViewModel
                                .openProviderKeyInstructions(settingsPage.newKeyProviderKindName)

                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.NoButton
                                cursorShape: parent.hoveredLink !== ""
                                    ? Qt.PointingHandCursor : Qt.ArrowCursor
                            }
                        }

                        // For a connected provider: the accurate meter is the
                        // provider's own dashboard — link straight to it.
                        Text {
                            visible: settingsPage.selectedProviderHasKey
                                     && settingsPage.credentialRosterViewModel
                                            .providerHasUsagePage(settingsPage.newKeyProviderKindName)
                            text: "Wondering what this key has spent?  "
                                  + "<a href=\"open\">Check usage on "
                                  + settingsPage.newKeyProviderKindName + "'s dashboard</a>"
                            // StyledText, not RichText. Text.linkColor is
                            // ignored under RichText — Qt draws the link in
                            // its own hard blue instead, which is a color
                            // from outside the theme showing up on screen.
                            textFormat: Text.StyledText
                            linkColor: JobCrushTheme.accentColor
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            onLinkActivated: settingsPage.credentialRosterViewModel
                                .openProviderUsagePage(settingsPage.newKeyProviderKindName)

                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.NoButton
                                cursorShape: parent.hoveredLink !== ""
                                    ? Qt.PointingHandCursor : Qt.ArrowCursor
                            }
                        }

                        Row {
                            visible: settingsPage.credentialRosterViewModel
                                         .providerNeedsKey(settingsPage.newKeyProviderKindName)
                            width: parent.width
                            spacing: 12

                            // Nickname: an input while adding, a plain display
                            // once the slot is filled.
                            Rectangle {
                                width: parent.width - actionButton.width - 12
                                height: 40
                                radius: 8
                                color: JobCrushTheme.appBackgroundColor
                                border.color: settingsPage.selectedProviderHasKey
                                    ? JobCrushTheme.positiveColor
                                    : (displayLabelInput.activeFocus
                                           ? JobCrushTheme.accentColor
                                           : JobCrushTheme.hairlineBorderColor)
                                border.width: 1

                                TextInput {
                                    id: displayLabelInput
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    verticalAlignment: TextInput.AlignVCenter
                                    visible: !settingsPage.selectedProviderHasKey
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    clip: true
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    visible: !settingsPage.selectedProviderHasKey
                                             && displayLabelInput.text.length === 0
                                             && !displayLabelInput.activeFocus
                                    text: "Key nickname  (\"my personal key\")"
                                    color: JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                }

                                // Filled slot: show the nickname they gave it.
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    visible: settingsPage.selectedProviderHasKey
                                    text: {
                                        settingsPage.credentialRosterViewModel.rosterRevision
                                        return settingsPage.credentialRosterViewModel
                                            .providerKeyNickname(settingsPage.newKeyProviderKindName)
                                    }
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                }
                            }

                            // One button, two jobs: "Add key" for an empty
                            // slot, "Delete key" for a filled one.
                            Rectangle {
                                id: actionButton

                                readonly property bool slotIsFilled:
                                    settingsPage.selectedProviderHasKey
                                readonly property bool addIsPossible:
                                    secretKeyInput.text.trim().length > 0

                                width: actionButtonLabel.implicitWidth + 32
                                height: 40
                                radius: 8
                                color: slotIsFilled
                                    ? (actionButtonMouseArea.containsMouse
                                           ? Qt.lighter(JobCrushTheme.callToActionColor, 1.12)
                                           : JobCrushTheme.callToActionColor)
                                    : (addIsPossible
                                           ? (actionButtonMouseArea.containsMouse
                                                  ? Qt.lighter(JobCrushTheme.positiveColor, 1.12)
                                                  : JobCrushTheme.positiveColor)
                                           : JobCrushTheme.cardBackgroundColor)

                                Text {
                                    id: actionButtonLabel
                                    anchors.centerIn: parent
                                    text: actionButton.slotIsFilled ? "Delete key" : "Add key"
                                    color: (actionButton.slotIsFilled || actionButton.addIsPossible)
                                        ? JobCrushTheme.onAccentTextColor : JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    font.weight: Font.DemiBold
                                }

                                MouseArea {
                                    id: actionButtonMouseArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: actionButton.slotIsFilled || actionButton.addIsPossible
                                    cursorShape: enabled
                                        ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    onClicked: {
                                        if (actionButton.slotIsFilled) {
                                            settingsPage.credentialRosterViewModel
                                                .deleteProviderKey(settingsPage.newKeyProviderKindName)
                                            return
                                        }
                                        settingsPage.credentialRosterViewModel.addCredential(
                                            settingsPage.newKeyProviderKindName,
                                            secretKeyInput.text,
                                            displayLabelInput.text)
                                        secretKeyInput.clear()
                                        displayLabelInput.clear()
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ==========================================================
            // The soul
            // ==========================================================
            Column {
                width: parent.width
                spacing: 12

                Text {
                    text: "AIBrain — the soul"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }

                Text {
                    width: parent.width
                    text: "The agent's identity lives in plain text files — prime "
                          + "directives (hard law) and soul (personality plus your "
                          + "voice profile). Edit them with any editor; the next "
                          + "request reads the new soul. No recompiling."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                Row {
                    spacing: 12

                    Rectangle {
                        width: openSoulFolderLabel.implicitWidth + 28
                        height: 36
                        radius: 8
                        color: openSoulFolderMouseArea.containsMouse
                            ? Qt.lighter(JobCrushTheme.accentColor, 1.12)
                            : JobCrushTheme.accentColor

                        Text {
                            id: openSoulFolderLabel
                            anchors.centerIn: parent
                            text: "Open soul folder"
                            color: JobCrushTheme.onAccentTextColor
                            font.pixelSize: JobCrushTheme.bodyFontSize
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            id: openSoulFolderMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: settingsPage.preferencesViewModel.openSoulFolder()
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: settingsPage.preferencesViewModel.soulFolderPath
                        color: JobCrushTheme.mutedTextColor
                        font.pixelSize: JobCrushTheme.smallFontSize
                        elide: Text.ElideMiddle
                        width: Math.min(implicitWidth, settingsColumn.width - 220)
                    }
                }
            }

            // ==========================================================
            // Active Jobs folder and AI Buddy Mode
            // ==========================================================
            Column {
                id: activeJobsSection
                width: parent.width
                spacing: 12

                Text {
                    text: "Active Jobs folder and AI Buddy Mode"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }

                Text {
                    width: parent.width
                    text: "Every job on your board has its own folder in here. The "
                          + "folder holds a file named JobQuest.txt that says what the "
                          + "job is and where it stands, and it is where your resume and "
                          + "cover letter for that job go. Move a card on the board and "
                          + "its file changes. Change the file and the card moves."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                Row {
                    spacing: 12

                    Rectangle {
                        width: openActiveJobsLabel.implicitWidth + 28
                        height: 36
                        radius: 8
                        color: openActiveJobsMouseArea.containsMouse
                            ? Qt.lighter(JobCrushTheme.accentColor, 1.12)
                            : JobCrushTheme.accentColor

                        Text {
                            id: openActiveJobsLabel
                            anchors.centerIn: parent
                            text: "Open the folder"
                            color: JobCrushTheme.onAccentTextColor
                            font.pixelSize: JobCrushTheme.bodyFontSize
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            id: openActiveJobsMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: settingsPage.activeJobsFolderViewModel.openFolder()
                        }
                    }

                    Rectangle {
                        width: moveActiveJobsLabel.implicitWidth + 28
                        height: 36
                        radius: 8
                        // Off while Job Crush works through the job folders.
                        opacity: moveActiveJobsMouseArea.enabled ? 1.0 : 0.45
                        color: "transparent"
                        border.width: 1
                        border.color: moveActiveJobsMouseArea.containsMouse
                            ? JobCrushTheme.accentColor
                            : JobCrushTheme.hairlineBorderColor

                        Text {
                            id: moveActiveJobsLabel
                            anchors.centerIn: parent
                            text: "Use a different folder"
                            color: JobCrushTheme.primaryTextColor
                            font.pixelSize: JobCrushTheme.bodyFontSize
                        }

                        MouseArea {
                            id: moveActiveJobsMouseArea
                            anchors.fill: parent
                            enabled: !settingsPage.activeJobsFolderViewModel.isWorkingOnFolders
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: activeJobsFolderPicker.open()
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: settingsPage.activeJobsFolderViewModel.folderPath
                        color: JobCrushTheme.mutedTextColor
                        font.pixelSize: JobCrushTheme.smallFontSize
                        elide: Text.ElideMiddle
                        width: Math.min(implicitWidth, settingsColumn.width - 420)
                    }
                }

                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: settingsPage.activeJobsFolderViewModel.lastLookText
                    color: JobCrushTheme.primaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                // ---- Folder work in progress ----
                // Shows while Job Crush copies, reads or writes job folders.
                // The sentence names the step and the count. The bar fills as
                // the count goes up. When the step does not know its count
                // yet, a short block slides back and forth instead.
                Column {
                    width: parent.width
                    spacing: 6
                    visible: settingsPage.activeJobsFolderViewModel.isWorkingOnFolders

                    Text {
                        width: parent.width
                        text: settingsPage.activeJobsFolderViewModel.folderWorkText
                        color: JobCrushTheme.primaryTextColor
                        font.pixelSize: JobCrushTheme.smallFontSize
                        wrapMode: Text.Wrap
                    }

                    Rectangle {
                        id: folderWorkTrack
                        width: Math.min(parent.width, 420)
                        height: 8
                        radius: 4
                        color: JobCrushTheme.panelBackgroundColor
                        border.width: 1
                        border.color: JobCrushTheme.hairlineBorderColor
                        clip: true

                        readonly property real workFraction:
                            settingsPage.activeJobsFolderViewModel.folderWorkFraction

                        // The filled part, when the count is known.
                        Rectangle {
                            visible: folderWorkTrack.workFraction >= 0
                            width: folderWorkTrack.width
                                   * Math.max(0, Math.min(1, folderWorkTrack.workFraction))
                            height: parent.height
                            radius: parent.radius
                            color: JobCrushTheme.accentColor
                        }

                        // The sliding block, when the count is not known yet.
                        Rectangle {
                            id: folderWorkSlidingBlock
                            visible: folderWorkTrack.workFraction < 0
                            width: folderWorkTrack.width / 4
                            height: parent.height
                            radius: parent.radius
                            color: JobCrushTheme.accentColor

                            SequentialAnimation on x {
                                running: folderWorkSlidingBlock.visible
                                         && folderWorkSlidingBlock.parent.visible
                                loops: Animation.Infinite
                                NumberAnimation {
                                    from: 0
                                    to: folderWorkTrack.width - folderWorkSlidingBlock.width
                                    duration: 900
                                }
                                NumberAnimation {
                                    from: folderWorkTrack.width - folderWorkSlidingBlock.width
                                    to: 0
                                    duration: 900
                                }
                            }
                        }
                    }
                }

                // ---- Job folders that need a fix ----
                Rectangle {
                    width: parent.width
                    visible: settingsPage.activeJobsFolderViewModel
                                 .folderProblemSentences.length > 0
                    height: folderProblemColumn.implicitHeight + 24
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.width: 1
                    border.color: JobCrushTheme.noticeTextColor

                    Column {
                        id: folderProblemColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 12
                        spacing: 6

                        Text {
                            width: parent.width
                            text: "These job folders need a fix before they can go on "
                                  + "your board. Fix the file, save it, and Job Crush "
                                  + "reads it again on its own."
                            color: JobCrushTheme.noticeTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                        }

                        Repeater {
                            model: settingsPage.activeJobsFolderViewModel.folderProblemSentences

                            delegate: Text {
                                required property var modelData
                                width: folderProblemColumn.width
                                text: modelData
                                color: JobCrushTheme.secondaryTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }

                // ---- Bringing in jobs from somewhere else ----
                Text {
                    width: parent.width
                    text: "Already have folders of jobs you applied to? Bring them in. "
                          + "Pick a folder that holds one folder per job. Each one is "
                          + "copied into your Active Jobs folder and put on your board. "
                          + "Your original folders are not changed."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    width: importJobFoldersLabel.implicitWidth + 28
                    height: 36
                    radius: 8
                    // Off while Job Crush works through the job folders.
                    opacity: importJobFoldersMouseArea.enabled ? 1.0 : 0.45
                    color: importJobFoldersMouseArea.containsMouse
                        ? Qt.lighter(JobCrushTheme.accentColor, 1.12)
                        : JobCrushTheme.accentColor

                    Text {
                        id: importJobFoldersLabel
                        anchors.centerIn: parent
                        text: "Import a folder"
                        color: JobCrushTheme.onAccentTextColor
                        font.pixelSize: JobCrushTheme.bodyFontSize
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        id: importJobFoldersMouseArea
                        anchors.fill: parent
                        enabled: !settingsPage.activeJobsFolderViewModel.isWorkingOnFolders
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: importJobFoldersPicker.open()
                    }
                }

                // ---- AI Buddy Mode ----
                Rectangle {
                    width: parent.width
                    height: aiBuddyColumn.implicitHeight + 28
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.width: 1
                    border.color: JobCrushTheme.hairlineBorderColor

                    Column {
                        id: aiBuddyColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 14
                        spacing: 10

                        Text {
                            text: "AI Buddy Mode"
                            color: JobCrushTheme.primaryTextColor
                            font.pixelSize: JobCrushTheme.bodyFontSize
                            font.weight: Font.DemiBold
                        }

                        Text {
                            width: parent.width
                            text: "Job Crush finds jobs on many sites, but not all of "
                                  + "them. If you use an outside AI to find jobs or help "
                                  + "you apply, it can keep Job Crush up to date for you. "
                                  + "Copy these instructions and paste them into your AI "
                                  + "once. After that, every job it helps you with shows "
                                  + "up on your board."
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }

                        Rectangle {
                            width: copyAiBuddyLabel.implicitWidth + 28
                            height: 36
                            radius: 8
                            color: copyAiBuddyMouseArea.containsMouse
                                ? Qt.lighter(JobCrushTheme.accentColor, 1.12)
                                : JobCrushTheme.accentColor

                            Text {
                                id: copyAiBuddyLabel
                                anchors.centerIn: parent
                                text: "Copy instructions"
                                color: JobCrushTheme.onAccentTextColor
                                font.pixelSize: JobCrushTheme.bodyFontSize
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                id: copyAiBuddyMouseArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: settingsPage.activeJobsFolderViewModel
                                               .copyAiBuddyInstructions()
                            }
                        }

                        // What gets copied, so nobody pastes something they
                        // have not read. Folded away until asked for: it is
                        // long, and most people only need the button.
                        Text {
                            id: showInstructionsToggle
                            property bool instructionsAreShown: false
                            text: instructionsAreShown ? "hide what gets copied"
                                                       : "show what gets copied"
                            color: showInstructionsMouseArea.containsMouse
                                ? JobCrushTheme.accentColor
                                : JobCrushTheme.mutedTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            font.underline: showInstructionsMouseArea.containsMouse

                            MouseArea {
                                id: showInstructionsMouseArea
                                anchors.fill: parent
                                anchors.margins: -3
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: showInstructionsToggle.instructionsAreShown =
                                               !showInstructionsToggle.instructionsAreShown
                            }
                        }

                        Text {
                            width: parent.width
                            visible: showInstructionsToggle.instructionsAreShown
                            text: settingsPage.activeJobsFolderViewModel.aiBuddyInstructions
                            color: JobCrushTheme.mutedTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            font.family: "monospace"
                            wrapMode: Text.Wrap
                        }
                    }
                }

                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: settingsPage.activeJobsFolderViewModel.lastActionText
                    color: JobCrushTheme.positiveColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                // ---- AI apps working Job Crush directly ----
                Rectangle {
                    width: parent.width
                    height: aiAppsColumn.implicitHeight + 28
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.width: 1
                    border.color: JobCrushTheme.hairlineBorderColor

                    Column {
                        id: aiAppsColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 14
                        spacing: 10

                        Text {
                            text: "Let AI apps work Job Crush"
                            color: JobCrushTheme.primaryTextColor
                            font.pixelSize: JobCrushTheme.bodyFontSize
                            font.weight: Font.DemiBold
                        }

                        Text {
                            width: parent.width
                            text: "Claude desktop and other AI apps can work your board "
                                  + "directly. Tell your AI \"I applied to the FlexJobs one "
                                  + "yesterday\" and the card moves. The AI can list your "
                                  + "jobs, add one, mark one applied, move one, add a note, "
                                  + "and tell you what is waiting on you. Job Crush must be "
                                  + "open. Only programs on this computer, run by you, can "
                                  + "connect."
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }

                        Item {
                            width: aiAppsAllowedRow.implicitWidth
                            height: aiAppsAllowedRow.implicitHeight

                            Row {
                                id: aiAppsAllowedRow
                                spacing: 10

                                Rectangle {
                                    id: aiAppsAllowedBox
                                    width: 22
                                    height: 22
                                    radius: 5
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: settingsPage.aiAppConnectionViewModel.connectionIsOpen
                                        ? JobCrushTheme.positiveColor
                                        : "transparent"
                                    border.width: 2
                                    border.color: settingsPage.aiAppConnectionViewModel.connectionIsOpen
                                        ? JobCrushTheme.positiveColor
                                        : JobCrushTheme.secondaryTextColor

                                    Text {
                                        anchors.centerIn: parent
                                        visible: settingsPage.aiAppConnectionViewModel.connectionIsOpen
                                        text: "\u2713"
                                        color: JobCrushTheme.onAccentTextColor
                                        font.pixelSize: 15
                                        font.weight: Font.Bold
                                    }
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Let AI apps work your board"
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                }

                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: settingsPage.aiAppConnectionViewModel.connectionIsOpen =
                                               !settingsPage.aiAppConnectionViewModel.connectionIsOpen
                            }
                        }

                        Text {
                            width: parent.width
                            visible: text.length > 0
                            text: settingsPage.aiAppConnectionViewModel.problemText
                            color: JobCrushTheme.noticeTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }

                        Text {
                            width: parent.width
                            text: "To set up Claude desktop: copy the text below. In Claude "
                                  + "desktop, open Settings, then Developer, then Edit Config. "
                                  + "That opens a file. Paste the text in, save the file, and "
                                  + "restart Claude desktop. If the file already has an "
                                  + "\"mcpServers\" part, add only the \"job-crush\" part "
                                  + "inside it."
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }

                        Rectangle {
                            width: copyClaudeSettingsLabel.implicitWidth + 28
                            height: 36
                            radius: 8
                            color: copyClaudeSettingsMouseArea.containsMouse
                                ? Qt.lighter(JobCrushTheme.accentColor, 1.12)
                                : JobCrushTheme.accentColor

                            Text {
                                id: copyClaudeSettingsLabel
                                anchors.centerIn: parent
                                text: "Copy the Claude desktop text"
                                color: JobCrushTheme.onAccentTextColor
                                font.pixelSize: JobCrushTheme.bodyFontSize
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                id: copyClaudeSettingsMouseArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: settingsPage.aiAppConnectionViewModel
                                               .copyClaudeDesktopSettings()
                            }
                        }

                        Text {
                            width: parent.width
                            text: settingsPage.aiAppConnectionViewModel.claudeDesktopSettingsText
                            color: JobCrushTheme.mutedTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            font.family: "monospace"
                            wrapMode: Text.WrapAnywhere
                        }

                        Text {
                            width: parent.width
                            visible: text.length > 0
                            text: settingsPage.aiAppConnectionViewModel.lastActionText
                            color: JobCrushTheme.positiveColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }
                    }
                }

                FolderDialog {
                    id: activeJobsFolderPicker
                    title: "Pick your Active Jobs folder"
                    onAccepted: settingsPage.activeJobsFolderViewModel
                                    .useFolder(selectedFolder.toString())
                }

                FolderDialog {
                    id: importJobFoldersPicker
                    title: "Pick the folder that holds your job folders"
                    onAccepted: settingsPage.activeJobsFolderViewModel
                                    .importJobFoldersFrom(selectedFolder.toString())
                }
            }

            // ==========================================================
            // JobScout — job listings
            // ==========================================================
            Column {
                width: parent.width
                spacing: 12

                Text {
                    text: "JobScout — job listings"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }

                Text {
                    width: parent.width
                    text: "Tick the job sites you want watched. Every one of these is "
                          + "free to use, and a ticked site gets its own tab over on "
                          + "Discoveries. Untick it and the tab goes away with it."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                // ---- The sites ---------------------------------------
                Rectangle {
                    width: parent.width
                    height: jobSourceListColumn.implicitHeight + 28
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.color: JobCrushTheme.hairlineBorderColor
                    border.width: 1

                    Column {
                        id: jobSourceListColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 14
                        spacing: 10

                        Repeater {
                            model: settingsPage.jobSourceRosterViewModel.allJobSources

                            delegate: Column {
                                id: jobSourceRow

                                required property var modelData

                                width: jobSourceListColumn.width
                                spacing: 8

                                // The box can only be ticked when the site is
                                // ready to answer — client written, and any
                                // free key filled in below.
                                // accessKeyRevision is read on purpose: it is
                                // what tells this binding a key just landed,
                                // since sourceHasWhatItNeeds is a plain call
                                // with nothing for QML to watch.
                                readonly property bool canBeUsed:
                                    modelData.clientIsBuilt
                                    && settingsPage.jobSourceRosterViewModel.accessKeyRevision >= 0
                                    && settingsPage.jobSourceRosterViewModel
                                           .sourceHasWhatItNeeds(modelData.storageName)

                                // The key boxes show for any built site that
                                // wants a key, whether or not one is in yet —
                                // that is where the user goes to put it in,
                                // and where they go to take it out again.
                                readonly property bool wantsAKey:
                                    modelData.clientIsBuilt && modelData.requiresAccessKey

                                Row {
                                    width: parent.width
                                    spacing: 10

                                // ---- The tick: watch this site or don't ----
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 22
                                    height: 22
                                    radius: 5
                                    // Ticked AND able to run. A site whose key
                                    // was just cleared is not being swept any
                                    // more, so the tick has to say so.
                                    readonly property bool isTickedAndReady:
                                        jobSourceRow.modelData.isEnabled
                                        && jobSourceRow.canBeUsed

                                    color: isTickedAndReady
                                        ? JobCrushTheme.positiveColor : "transparent"
                                    border.width: 2
                                    border.color: jobSourceRow.canBeUsed
                                        ? (isTickedAndReady
                                               ? JobCrushTheme.positiveColor
                                               : JobCrushTheme.secondaryTextColor)
                                        : JobCrushTheme.hairlineBorderColor
                                    // Faded means "not available". A site that
                                    // is only waiting on a key stays bright,
                                    // because it IS available — the key boxes
                                    // are right underneath it.
                                    opacity: jobSourceRow.modelData.clientIsBuilt ? 1.0 : 0.45

                                    Text {
                                        anchors.centerIn: parent
                                        visible: parent.isTickedAndReady
                                        text: "\u2713"
                                        color: JobCrushTheme.onAccentTextColor
                                        font.pixelSize: 15
                                        font.weight: Font.Bold
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: jobSourceRow.canBeUsed
                                        cursorShape: enabled
                                            ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        onClicked: settingsPage.jobSourceRosterViewModel
                                            .setSourceEnabled(jobSourceRow.modelData.storageName,
                                                              !jobSourceRow.modelData.isEnabled)
                                    }
                                }

                                Column {
                                    width: jobSourceRow.width - 32
                                    spacing: 2

                                    Text {
                                        width: parent.width
                                        text: jobSourceRow.modelData.displayName
                                              + (jobSourceRow.modelData.requiresAccessKey
                                                     ? "   (free sign-up)" : "")
                                        color: jobSourceRow.modelData.clientIsBuilt
                                            ? JobCrushTheme.primaryTextColor
                                            : JobCrushTheme.mutedTextColor
                                        font.pixelSize: JobCrushTheme.bodyFontSize
                                        font.weight: Font.DemiBold
                                    }

                                    Text {
                                        width: parent.width
                                        visible: jobSourceRow.modelData.clientIsBuilt
                                        text: jobSourceRow.modelData.coverageBlurb
                                        color: JobCrushTheme.secondaryTextColor
                                        font.pixelSize: JobCrushTheme.smallFontSize
                                        wrapMode: Text.Wrap
                                    }

                                    // What is standing in the way, when
                                    // something is. Its own line, so it never
                                    // costs the user the description of the
                                    // site itself. The "accessKeyRevision >= 0"
                                    // test is always true. It is there so QML
                                    // re-reads the reason each time a key is
                                    // saved. The same trick is used on the
                                    // key boxes below.
                                    Text {
                                        width: parent.width
                                        visible: text.length > 0
                                        text: settingsPage.jobSourceRosterViewModel
                                                  .accessKeyRevision >= 0
                                            ? settingsPage.jobSourceRosterViewModel
                                                  .reasonSourceCannotBeUsed(
                                                      jobSourceRow.modelData.storageName)
                                            : ""
                                        color: jobSourceRow.modelData.clientIsBuilt
                                            ? JobCrushTheme.noticeTextColor
                                            : JobCrushTheme.mutedTextColor
                                        font.pixelSize: JobCrushTheme.smallFontSize
                                        wrapMode: Text.Wrap
                                    }

                                    Text {
                                        // "Companies you follow" is not a
                                        // website, so it gets no link. One
                                        // that does nothing when clicked is
                                        // worse than none at all.
                                        visible: jobSourceRow.modelData
                                                     .officialSiteUrl.length > 0
                                        text: "<a href=\"open\">Visit "
                                              + jobSourceRow.modelData.displayName + "</a>"
                                        // StyledText, not RichText: linkColor
                                        // is ignored under RichText and Qt
                                        // draws its own hard blue instead.
                                        textFormat: Text.StyledText
                                        linkColor: JobCrushTheme.accentColor
                                        color: JobCrushTheme.mutedTextColor
                                        font.pixelSize: JobCrushTheme.smallFontSize
                                        onLinkActivated: settingsPage.jobSourceRosterViewModel
                                            .openSourceWebsite(jobSourceRow.modelData.storageName)

                                        MouseArea {
                                            anchors.fill: parent
                                            acceptedButtons: Qt.NoButton
                                            cursorShape: parent.hoveredLink !== ""
                                                ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        }
                                    }
                                }
                                }

                                // ---- The free key, for the sites that want one ----
                                Column {
                                    visible: jobSourceRow.wantsAKey
                                    width: jobSourceRow.width - 32
                                    x: 32
                                    spacing: 6

                                    Text {
                                        width: parent.width
                                        visible: text.length > 0
                                        text: jobSourceRow.modelData.accessKeyHelpBlurb
                                        color: JobCrushTheme.mutedTextColor
                                        font.pixelSize: JobCrushTheme.smallFontSize
                                        wrapMode: Text.Wrap
                                    }

                                    Text {
                                        visible: jobSourceRow.modelData.accessKeySignupUrl.length > 0
                                        text: "<a href=\"key\">Get a free "
                                              + jobSourceRow.modelData.displayName + " key</a>"
                                        // StyledText, not RichText: linkColor
                                        // is ignored under RichText and Qt
                                        // draws its own hard blue instead.
                                        textFormat: Text.StyledText
                                        linkColor: JobCrushTheme.accentColor
                                        color: JobCrushTheme.mutedTextColor
                                        font.pixelSize: JobCrushTheme.smallFontSize
                                        onLinkActivated: settingsPage.jobSourceRosterViewModel
                                            .openAccessKeySignup(
                                                jobSourceRow.modelData.storageName)

                                        MouseArea {
                                            anchors.fill: parent
                                            acceptedButtons: Qt.NoButton
                                            cursorShape: parent.hoveredLink !== ""
                                                ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        }
                                    }

                                    InlineEditField {
                                        width: parent.width
                                        labelText: "API key"
                                        placeholderText: "paste the key they emailed you"
                                        // accessKeyRevision is read so this
                                        // re-reads after a save. Without it
                                        // the box compares what you type
                                        // against a value from startup and
                                        // saves again every time you leave it.
                                        fieldText: settingsPage.jobSourceRosterViewModel
                                                       .accessKeyRevision >= 0
                                            ? settingsPage.jobSourceRosterViewModel
                                                  .accessKeyFor(
                                                      jobSourceRow.modelData.storageName)
                                            : ""
                                        onEditingCommitted: function(newText) {
                                            settingsPage.jobSourceRosterViewModel.setAccessKey(
                                                jobSourceRow.modelData.storageName, newText)
                                        }
                                    }

                                    InlineEditField {
                                        visible: jobSourceRow.modelData.requiresRegisteredEmail
                                        width: parent.width
                                        labelText: "The email you registered it with"
                                        placeholderText: "the same address, exactly"
                                        fieldText: settingsPage.jobSourceRosterViewModel
                                                       .accessKeyRevision >= 0
                                            ? settingsPage.jobSourceRosterViewModel
                                                  .registeredEmailFor(
                                                      jobSourceRow.modelData.storageName)
                                            : ""
                                        onEditingCommitted: function(newText) {
                                            settingsPage.jobSourceRosterViewModel
                                                .setRegisteredEmail(
                                                    jobSourceRow.modelData.storageName, newText)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ---- Companies you're watching -----------------------
                //
                // The other half of job discovery. A job site answers "what
                // jobs like this exist?". This answers "what is Acme hiring
                // for right now?" — and for anyone with a list of places they
                // actually want to work, that is the better question.
                Text {
                    width: parent.width
                    text: "Watch a company and Job Crush reads their whole careers page "
                          + "every time you scout — the employer's own posting, all of "
                          + "it, and gone from the list when the job is filled. Works "
                          + "for any company on Greenhouse, Lever, Ashby or SmartRecruiters. "
                          + "Workday companies are searched for the job titles in your "
                          + "profile below, since their sites hold thousands of jobs."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    width: parent.width
                    height: followedEmployerColumn.implicitHeight + 28
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.color: JobCrushTheme.hairlineBorderColor
                    border.width: 1

                    Column {
                        id: followedEmployerColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 14
                        spacing: 10

                        // The companies already being watched.
                        Repeater {
                            model: settingsPage.followedEmployerListViewModel.followedEmployers

                            delegate: Item {
                                id: followedEmployerRow

                                required property var modelData

                                width: followedEmployerColumn.width
                                height: 34

                                Text {
                                    id: followedEmployerName
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    // Capped, or a long name runs on under the
                                    // button and disappears behind it.
                                    width: Math.min(implicitWidth,
                                                    parent.width
                                                    - stopWatchingButton.width - 120)
                                    elide: Text.ElideRight
                                    text: followedEmployerRow.modelData.displayName
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    font.weight: Font.DemiBold
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: followedEmployerName.right
                                    anchors.leftMargin: 10
                                    anchors.right: stopWatchingButton.left
                                    anchors.rightMargin: 12
                                    text: "on " + followedEmployerRow.modelData.boardDisplayName
                                    color: JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.smallFontSize
                                    elide: Text.ElideRight
                                }

                                Rectangle {
                                    id: stopWatchingButton
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.right: parent.right
                                    width: stopWatchingLabel.implicitWidth + 22
                                    height: 28
                                    radius: 6
                                    color: stopWatchingMouseArea.containsMouse
                                        ? JobCrushTheme.cardBackgroundColor : "transparent"
                                    border.width: 1
                                    border.color: JobCrushTheme.hairlineBorderColor

                                    Text {
                                        id: stopWatchingLabel
                                        anchors.centerIn: parent
                                        text: "Stop watching"
                                        color: JobCrushTheme.secondaryTextColor
                                        font.pixelSize: JobCrushTheme.smallFontSize
                                    }

                                    MouseArea {
                                        id: stopWatchingMouseArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: settingsPage.followedEmployerListViewModel
                                            .stopFollowing(
                                                followedEmployerRow.modelData.employerKey)
                                    }
                                }
                            }
                        }

                        Text {
                            width: parent.width
                            visible: settingsPage.followedEmployerListViewModel
                                         .followedEmployerCount === 0
                            text: "Not watching anyone yet."
                            color: JobCrushTheme.mutedTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                        }

                        // ---- Add one ----
                        Item {
                            width: parent.width
                            height: 34

                            Rectangle {
                                id: followCompanyBox
                                anchors.left: parent.left
                                anchors.right: followCompanyButton.left
                                anchors.rightMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                height: 34
                                radius: 6
                                color: JobCrushTheme.appBackgroundColor
                                border.color: followCompanyInput.activeFocus
                                    ? JobCrushTheme.accentColor
                                    : JobCrushTheme.hairlineBorderColor
                                border.width: followCompanyInput.activeFocus ? 2 : 1
                                clip: true

                                TextInput {
                                    id: followCompanyInput
                                    anchors.fill: parent
                                    anchors.leftMargin: 9
                                    anchors.rightMargin: 9
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    selectionColor: JobCrushTheme.accentColor
                                    selectedTextColor: JobCrushTheme.onAccentTextColor
                                    selectByMouse: true

                                    Keys.onReturnPressed: followCompanyButton.follow()
                                    Keys.onEnterPressed: followCompanyButton.follow()
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    visible: followCompanyInput.text.length === 0
                                             && !followCompanyInput.activeFocus
                                    text: "Paste a link to any job at the company"
                                    color: JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    elide: Text.ElideRight
                                }
                            }

                            Rectangle {
                                id: followCompanyButton
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                width: followCompanyLabel.implicitWidth + 28
                                height: 34
                                radius: 6

                                readonly property bool canBePressed:
                                    followCompanyInput.text.trim().length > 0

                                function follow() {
                                    if (!canBePressed) {
                                        return
                                    }
                                    settingsPage.followedEmployerListViewModel
                                        .followFromLink(followCompanyInput.text)
                                    followCompanyInput.text = ""
                                }

                                color: canBePressed
                                    ? (followCompanyMouseArea.containsMouse
                                           ? Qt.lighter(JobCrushTheme.callToActionColor, 1.15)
                                           : JobCrushTheme.callToActionColor)
                                    : JobCrushTheme.cardBackgroundColor

                                Text {
                                    id: followCompanyLabel
                                    anchors.centerIn: parent
                                    text: "Watch them"
                                    color: followCompanyButton.canBePressed
                                        ? JobCrushTheme.onAccentTextColor
                                        : JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.smallFontSize
                                    font.weight: Font.DemiBold
                                }

                                MouseArea {
                                    id: followCompanyMouseArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: followCompanyButton.canBePressed
                                    cursorShape: enabled
                                        ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    onClicked: followCompanyButton.follow()
                                }
                            }
                        }

                        // A starter list, for people who do not know where to
                        // begin: C++ and Qt employers whose feeds were checked.
                        Row {
                            spacing: 10

                            Rectangle {
                                width: starterListLabel.implicitWidth + 28
                                height: 34
                                radius: 6
                                color: "transparent"
                                border.width: 1
                                border.color: starterListMouseArea.containsMouse
                                    ? JobCrushTheme.accentColor
                                    : JobCrushTheme.hairlineBorderColor

                                Text {
                                    id: starterListLabel
                                    anchors.centerIn: parent
                                    text: "Add the C++ and Qt starter list"
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.smallFontSize
                                }

                                MouseArea {
                                    id: starterListMouseArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: settingsPage.followedEmployerListViewModel
                                                   .followTheCppQtStarterList()
                                }
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Medical, defense, automotive and robotics companies that "
                                      + "hire C++ and Qt people. Remove any you don't want."
                                color: JobCrushTheme.mutedTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }
                        }

                        // What the last add or removal did. Never a bare no.
                        Text {
                            width: parent.width
                            visible: text.length > 0
                            text: settingsPage.followedEmployerListViewModel.lastActionText
                            color: JobCrushTheme.secondaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                            wrapMode: Text.Wrap
                        }
                    }
                }

                // ---- What the user is looking for --------------------
                Text {
                    width: parent.width
                    text: "What are you after? Top Prospects ranks everything JobScout "
                          + "finds against this — with plain arithmetic, not your AI "
                          + "credits. Nothing here is sent anywhere."
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.smallFontSize
                    wrapMode: Text.Wrap
                }

                // A ready-made profile for C++ and Qt work. It only adds;
                // nothing already typed is removed.
                Row {
                    spacing: 10

                    Rectangle {
                        width: cppQtPresetLabel.implicitWidth + 28
                        height: 34
                        radius: 6
                        color: "transparent"
                        border.width: 1
                        border.color: cppQtPresetMouseArea.containsMouse
                            ? JobCrushTheme.accentColor
                            : JobCrushTheme.hairlineBorderColor

                        Text {
                            id: cppQtPresetLabel
                            anchors.centerIn: parent
                            text: "Fill in the C++ and Qt preset"
                            color: JobCrushTheme.primaryTextColor
                            font.pixelSize: JobCrushTheme.smallFontSize
                        }

                        MouseArea {
                            id: cppQtPresetMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: cppQtPresetResult.text =
                                settingsPage.jobSearchProfileViewModel.addTheCppQtPreset()
                        }
                    }

                    Text {
                        id: cppQtPresetResult
                        anchors.verticalCenter: parent.verticalCenter
                        width: settingsColumn.width - cppQtPresetLabel.implicitWidth - 50
                        text: "Adds job titles and skills for C++ and Qt work. You can "
                              + "change any of them."
                        color: JobCrushTheme.mutedTextColor
                        font.pixelSize: JobCrushTheme.smallFontSize
                        wrapMode: Text.Wrap
                    }
                }

                Rectangle {
                    width: parent.width
                    height: searchProfileColumn.implicitHeight + 32
                    radius: 8
                    color: JobCrushTheme.panelBackgroundColor
                    border.color: JobCrushTheme.hairlineBorderColor
                    border.width: 1

                    Column {
                        id: searchProfileColumn
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 16
                        spacing: 12

                        // Job titles.
                        Column {
                            width: parent.width
                            spacing: 5

                            Text {
                                text: "Job titles you're going for"
                                color: JobCrushTheme.secondaryTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }

                            Text {
                                text: "Put a comma between each entry."
                                color: JobCrushTheme.mutedTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }

                            Rectangle {
                                width: parent.width
                                height: 40
                                radius: 8
                                color: JobCrushTheme.appBackgroundColor
                                border.color: targetJobTitlesInput.activeFocus
                                    ? JobCrushTheme.accentColor
                                    : JobCrushTheme.hairlineBorderColor
                                border.width: targetJobTitlesInput.activeFocus ? 2 : 1

                                TextInput {
                                    id: targetJobTitlesInput
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    clip: true
                                    text: settingsPage.jobSearchProfileViewModel.targetJobTitlesText
                                    onEditingFinished: settingsPage.jobSearchProfileViewModel
                                        .targetJobTitlesText = text
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    visible: targetJobTitlesInput.text.length === 0
                                             && !targetJobTitlesInput.activeFocus
                                    text: "Qt Developer, C++ Engineer  (separate with commas)"
                                    color: JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                }
                            }
                        }

                        // Skills.
                        Column {
                            width: parent.width
                            spacing: 5

                            Text {
                                text: "Skills you bring"
                                color: JobCrushTheme.secondaryTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }

                            Text {
                                text: "Put a comma between each entry."
                                color: JobCrushTheme.mutedTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }

                            Rectangle {
                                width: parent.width
                                height: 40
                                radius: 8
                                color: JobCrushTheme.appBackgroundColor
                                border.color: skillKeywordsInput.activeFocus
                                    ? JobCrushTheme.accentColor
                                    : JobCrushTheme.hairlineBorderColor
                                border.width: skillKeywordsInput.activeFocus ? 2 : 1

                                TextInput {
                                    id: skillKeywordsInput
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    clip: true
                                    text: settingsPage.jobSearchProfileViewModel.skillKeywordsText
                                    onEditingFinished: settingsPage.jobSearchProfileViewModel
                                        .skillKeywordsText = text
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    visible: skillKeywordsInput.text.length === 0
                                             && !skillKeywordsInput.activeFocus
                                    text: "Qt, QML, C++, MVVM, OpenGL"
                                    color: JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                }
                            }
                        }

                        // Where they'd work — chips, not a comma-separated line.
                        // "Pittsburgh, PA" has a comma IN it, so a separated
                        // box could never hold it. Each place is its own chip.
                        Column {
                            width: parent.width
                            spacing: 5
                            // Above whatever follows, so the suggestion
                            // drop-down is not painted over by the next field.
                            z: 10

                            Text {
                                text: "Where you'd work"
                                color: JobCrushTheme.secondaryTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }

                            Text {
                                width: parent.width
                                text: "Start typing and pick from the list, or type "
                                      + "anything and press Enter. Add as many as you "
                                      + "like.  This one FILTERS: jobs somewhere else "
                                      + "are held back, though remote jobs always come "
                                      + "through. Leave it empty and nothing is filtered."
                                color: JobCrushTheme.mutedTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                                wrapMode: Text.Wrap
                            }

                            TokenEntryField {
                                width: parent.width
                                tokens: settingsPage.jobSearchProfileViewModel
                                            .preferredWorkLocations
                                placeholderText: "Pittsburgh, PA   ·   Remote   ·   Ohio"
                                suggestionProvider: function(typedPrefix) {
                                    return settingsPage.jobSearchProfileViewModel
                                        .workLocationSuggestions(typedPrefix)
                                }
                                onTokenAdded: function(tokenText) {
                                    settingsPage.jobSearchProfileViewModel
                                        .addWorkLocation(tokenText)
                                }
                                onTokenRemovedAt: function(tokenIndex) {
                                    settingsPage.jobSearchProfileViewModel
                                        .removeWorkLocationAt(tokenIndex)
                                }
                            }
                        }

                        // Salary floor.
                        Column {
                            width: parent.width * 0.45
                            spacing: 5

                            Text {
                                text: "Lowest salary worth your time"
                                color: JobCrushTheme.secondaryTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                            }

                            Rectangle {
                                width: parent.width
                                height: 40
                                radius: 8
                                color: JobCrushTheme.appBackgroundColor
                                border.color: minimumSalaryInput.activeFocus
                                    ? JobCrushTheme.accentColor
                                    : JobCrushTheme.hairlineBorderColor
                                border.width: minimumSalaryInput.activeFocus ? 2 : 1

                                TextInput {
                                    id: minimumSalaryInput
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: JobCrushTheme.primaryTextColor
                                    font.pixelSize: JobCrushTheme.bodyFontSize
                                    clip: true
                                    text: settingsPage.jobSearchProfileViewModel
                                              .minimumSalaryText
                                    onEditingFinished: settingsPage.jobSearchProfileViewModel
                                        .minimumSalaryText = text
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    visible: minimumSalaryInput.text.length === 0
                                             && !minimumSalaryInput.activeFocus
                                    text: "leave blank if it's not a factor"
                                    color: JobCrushTheme.mutedTextColor
                                    font.pixelSize: JobCrushTheme.smallFontSize
                                }
                            }
                        }

                        // Remote only.
                        Row {
                            spacing: 10

                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 22
                                height: 22
                                radius: 5
                                color: settingsPage.jobSearchProfileViewModel.remoteRolesOnly
                                    ? JobCrushTheme.positiveColor : "transparent"
                                border.width: 2
                                border.color: settingsPage.jobSearchProfileViewModel.remoteRolesOnly
                                    ? JobCrushTheme.positiveColor
                                    : JobCrushTheme.secondaryTextColor

                                Text {
                                    anchors.centerIn: parent
                                    visible: settingsPage.jobSearchProfileViewModel.remoteRolesOnly
                                    text: "\u2713"
                                    color: JobCrushTheme.onAccentTextColor
                                    font.pixelSize: 15
                                    font.weight: Font.Bold
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: settingsPage.jobSearchProfileViewModel
                                        .remoteRolesOnly = !settingsPage.jobSearchProfileViewModel
                                            .remoteRolesOnly
                                }
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Remote roles only"
                                color: JobCrushTheme.primaryTextColor
                                font.pixelSize: JobCrushTheme.bodyFontSize
                            }
                        }
                    }
                }
            }

            // ==========================================================
            // Appearance
            // ==========================================================
            Column {
                width: parent.width
                spacing: 12

                Text {
                    text: "Appearance — board theme"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }

                Row {
                    spacing: 8

                    Repeater {
                        // Built from the theme files themselves, so adding a
                        // theme does not mean editing this page.
                        model: JobCrushTheme.availableThemes

                        delegate: Rectangle {
                            id: themeChip

                            required property var modelData

                            readonly property bool isSelected:
                                settingsPage.preferencesViewModel.boardThemeName
                                    === modelData.themeName

                            width: themeChipLabel.implicitWidth + 28
                            height: 34
                            radius: 17
                            color: isSelected ? JobCrushTheme.accentColor : "transparent"
                            border.color: isSelected
                                ? JobCrushTheme.accentColor
                                : JobCrushTheme.hairlineBorderColor
                            // Doubled on the selected chip for the same reason
                            // the provider tabs do it: Grayscale has no accent
                            // hue, so weight has to carry the selection too.
                            border.width: isSelected ? 2 : 1

                            Text {
                                id: themeChipLabel
                                anchors.centerIn: parent
                                text: themeChip.modelData.displayLabel
                                color: themeChip.isSelected
                                    ? JobCrushTheme.onAccentTextColor : JobCrushTheme.secondaryTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                                font.weight: themeChip.isSelected
                                    ? Font.DemiBold : Font.Normal
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: settingsPage.preferencesViewModel.boardThemeName
                                    = themeChip.modelData.themeName
                            }
                        }
                    }
                }
            }

            // ==========================================================
            // Tips. "hide tips" on the Moonlight page hides them until Job
            // Crush closes. This turns them off for good.
            // ==========================================================
            Column {
                width: parent.width
                spacing: 12

                Text {
                    text: "Tips"
                    color: JobCrushTheme.accentColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }

                // The whole line is the click target, not only the little box.
                Item {
                    width: showTipsRow.width
                    height: showTipsRow.height

                    Row {
                        id: showTipsRow
                        spacing: 10

                        readonly property bool isOn:
                            settingsPage.preferencesViewModel.moonlightTipsAreTurnedOn

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 18
                            height: 18
                            radius: 3
                            color: showTipsRow.isOn ? JobCrushTheme.accentColor : "transparent"
                            border.width: 1
                            border.color: JobCrushTheme.accentColor

                            Text {
                                anchors.centerIn: parent
                                visible: showTipsRow.isOn
                                text: "\u2713"
                                color: JobCrushTheme.onAccentTextColor
                                font.pixelSize: JobCrushTheme.smallFontSize
                                font.weight: Font.Bold
                            }
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Show tips on the Moonlight page"
                            color: JobCrushTheme.primaryTextColor
                            font.pixelSize: JobCrushTheme.bodyFontSize
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: settingsPage.preferencesViewModel.moonlightTipsAreTurnedOn
                            = !showTipsRow.isOn
                    }
                }
            }
        }
    }

    VerticalScrollBar {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.topMargin: 12
        anchors.bottomMargin: 12
        anchors.rightMargin: 4
        flickableTarget: settingsFlickable
    }

    // ==================================================================
    // "That brain would not connect"
    //
    // Ticking a box is a promise that the brain will answer. When the vendor
    // refuses, the tick comes straight back off — and saying nothing at that
    // moment would leave the user watching a checkbox undo itself for no
    // stated reason. So: what happened, in whose words, and what to do about
    // it. Never a status code on its own.
    //
    // It only ever appears after a check the USER started. Job Crush does not
    // greet anyone with an error box on launch.
    // ==================================================================
    Rectangle {
        id: connectionRefusalScreen

        anchors.fill: parent
        visible: settingsPage.brainConnectionViewModel.connectionRefusalIsShowing
        color: Qt.rgba(0, 0, 0, 0.55)
        z: 100

        // Catches every click on the dark area. A click there closes the
        // explanation and does not reach the page behind it, so nothing can
        // be ticked by accident while the explanation is on screen.
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            onClicked: settingsPage.brainConnectionViewModel.dismissConnectionRefusal()
        }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(520, settingsPage.width - 80)
            height: connectionRefusalColumn.implicitHeight + 44
            radius: 12
            color: JobCrushTheme.panelBackgroundColor
            border.width: 2
            border.color: JobCrushTheme.callToActionColor

            // The card itself is not a dismiss target — clicking the words you
            // are trying to read should not close them.
            MouseArea { anchors.fill: parent }

            Column {
                id: connectionRefusalColumn
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 22
                spacing: 12

                Text {
                    width: parent.width
                    text: settingsPage.brainConnectionViewModel.connectionRefusalTitle
                    color: JobCrushTheme.callToActionColor
                    font.pixelSize: JobCrushTheme.titleFontSize
                    font.weight: Font.Bold
                    wrapMode: Text.Wrap
                }

                // The vendor's own words, cleaned up for human eyes.
                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: settingsPage.brainConnectionViewModel.connectionRefusalReason
                    color: JobCrushTheme.primaryTextColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    wrapMode: Text.Wrap
                }

                // The half that makes this worth showing at all.
                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: settingsPage.brainConnectionViewModel.connectionRefusalNextStep
                    color: JobCrushTheme.secondaryTextColor
                    font.pixelSize: JobCrushTheme.bodyFontSize
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    anchors.right: parent.right
                    width: connectionRefusalDismissLabel.implicitWidth + 34
                    height: 36
                    radius: 8
                    color: connectionRefusalDismissMouseArea.containsMouse
                        ? Qt.lighter(JobCrushTheme.accentColor, 1.12)
                        : JobCrushTheme.accentColor

                    Text {
                        id: connectionRefusalDismissLabel
                        anchors.centerIn: parent
                        text: "Got it"
                        color: JobCrushTheme.onAccentTextColor
                        font.pixelSize: JobCrushTheme.bodyFontSize
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        id: connectionRefusalDismissMouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: settingsPage.brainConnectionViewModel
                            .dismissConnectionRefusal()
                    }
                }
            }
        }
    }

    // The provider chip selection for the key form (view-local UI state).
    property string newKeyProviderKindName: "anthropic"

    // Whether the selected provider's slot already holds a key. Reading
    // rosterRevision makes this re-evaluate on every roster change.
    readonly property bool selectedProviderHasKey: {
        credentialRosterViewModel.rosterRevision
        return credentialRosterViewModel.providerHasKey(newKeyProviderKindName)
    }
}
