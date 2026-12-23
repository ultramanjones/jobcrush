import QtQuick
import JobCrush

// JobCrushedCelebration
//
// The moment the user gets hired. The voice says "Job...", the words
// Job Crush fall from the top, and they land on the explosion. Cyan and
// magenta chunks fly off. Then the voice says "...crushed."
//
// Call play() to run it. A click anywhere ends it early.
//
// The sound plays through Qt Multimedia. If that module is not installed,
// the animation still runs, just with no sound.
Item {
    id: jobCrushedCelebration

    // When the explosion hits in the sound file, in milliseconds. The words
    // land on this. Measured from Job_Crushed-menacing-explosion.mp3.
    property int impactMilliseconds: 1400

    // How long the fall takes. The words start falling this long before the
    // impact, while the voice is still saying "Job".
    property int fallMilliseconds: 450

    // How long the whole thing stays up, start to finish. The sound is
    // about 3.7 seconds long.
    property int showMilliseconds: 4600

    // The two logo colors, for the flying chunks.
    readonly property color crushCyan: "#2ee6ff"
    readonly property color crushMagenta: "#ff3df2"

    readonly property int chunkCount: 40

    // 0 before the impact, then 0 to 1 while the chunks fly.
    property real burstProgress: 0

    // Made once, the first time it is needed. Null when Qt Multimedia is missing.
    property var soundPlayer: null

    visible: false

    function play() {
        stopEverything()
        makeSoundPlayerIfNeeded()
        aimTheChunks()
        visible = true
        opacity = 1
        if (soundPlayer !== null) {
            soundPlayer.stop()
            soundPlayer.play()
        }
        celebrationSequence.start()
    }

    function stopEverything() {
        celebrationSequence.stop()
        if (soundPlayer !== null) {
            soundPlayer.stop()
        }
        burstProgress = 0
        shakeOffset.x = 0
        wordsImage.y = -wordsImage.height
        flash.opacity = 0
        dimmer.opacity = 0
        visible = false
    }

    // Built from text, so a missing Qt Multimedia means no sound, not a
    // window that fails to load.
    function makeSoundPlayerIfNeeded() {
        if (soundPlayer !== null) {
            return
        }
        try {
            soundPlayer = Qt.createQmlObject(
                'import QtMultimedia\n'
                + 'MediaPlayer {\n'
                + '    source: "qrc:/assets/Job_Crushed-menacing-explosion.mp3"\n'
                + '    audioOutput: AudioOutput { volume: 1.0 }\n'
                + '}\n',
                jobCrushedCelebration, "JobCrushedSound")
        } catch (error) {
            console.warn("Job crushed: no sound, Qt Multimedia is not available.", error)
            soundPlayer = null
        }
    }

    // Every chunk gets a new start point, direction, speed, size and spin.
    function aimTheChunks() {
        for (let chunkIndex = 0; chunkIndex < chunkRepeater.count; ++chunkIndex) {
            const chunk = chunkRepeater.itemAt(chunkIndex)
            const angle = -Math.PI * (0.05 + 0.9 * Math.random()) // mostly upward and out
            const speed = 350 + Math.random() * 650
            chunk.startX = wordsImage.x + Math.random() * wordsImage.width
            chunk.startY = wordsImage.landedY + wordsImage.height * (0.45 + 0.5 * Math.random())
            chunk.velocityX = Math.cos(angle) * speed
            chunk.velocityY = Math.sin(angle) * speed
            chunk.spinDegrees = (Math.random() - 0.5) * 1080
            chunk.chunkSize = 6 + Math.random() * 16
        }
    }

    // A click anywhere ends it.
    MouseArea {
        anchors.fill: parent
        enabled: jobCrushedCelebration.visible
        onClicked: jobCrushedCelebration.stopEverything()
    }

    Rectangle {
        id: dimmer
        anchors.fill: parent
        color: "black"
        opacity: 0
    }

    // Everything that shakes on impact.
    Item {
        id: shakeOffset
        width: parent.width
        height: parent.height

        Image {
            id: wordsImage

            // Where the words come to rest: the middle of the window.
            readonly property real landedY: (jobCrushedCelebration.height - height) / 2

            source: "qrc:/assets/jobcrush-words.png"
            width: Math.min(jobCrushedCelebration.width * 0.6, 900)
            height: width * sourceSize.height / Math.max(1, sourceSize.width)
            x: (jobCrushedCelebration.width - width) / 2
            y: -height
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            transformOrigin: Item.Bottom
        }

        // The flying chunks. Each one moves on its own line, worked out from
        // burstProgress, with gravity pulling it down.
        Repeater {
            id: chunkRepeater
            model: jobCrushedCelebration.chunkCount

            delegate: Rectangle {
                id: chunk

                required property int index

                property real startX: 0
                property real startY: 0
                property real velocityX: 0
                property real velocityY: 0
                property real spinDegrees: 0
                property real chunkSize: 10

                readonly property real flightSeconds: 1.3
                readonly property real gravity: 1400
                readonly property real elapsed:
                    jobCrushedCelebration.burstProgress * flightSeconds

                visible: jobCrushedCelebration.burstProgress > 0
                width: chunkSize
                height: chunkSize * 0.7
                radius: 2
                color: index % 2 === 0 ? jobCrushedCelebration.crushMagenta
                                       : jobCrushedCelebration.crushCyan
                x: startX + velocityX * elapsed
                y: startY + velocityY * elapsed + 0.5 * gravity * elapsed * elapsed
                rotation: spinDegrees * jobCrushedCelebration.burstProgress
                opacity: 1 - jobCrushedCelebration.burstProgress
            }
        }
    }

    // A quick white flash on impact.
    Rectangle {
        id: flash
        anchors.fill: parent
        color: "white"
        opacity: 0
    }

    SequentialAnimation {
        id: celebrationSequence

        // The voice says "Job". The screen darkens while it does.
        ParallelAnimation {
            NumberAnimation {
                target: dimmer; property: "opacity"
                to: 0.65; duration: 400
            }
            PauseAnimation {
                duration: jobCrushedCelebration.impactMilliseconds
                          - jobCrushedCelebration.fallMilliseconds
            }
        }

        // The fall, speeding up as it goes.
        NumberAnimation {
            target: wordsImage; property: "y"
            from: -wordsImage.height; to: wordsImage.landedY
            duration: jobCrushedCelebration.fallMilliseconds
            easing.type: Easing.InQuad
        }

        // Impact: bounce, shake, flash and chunks, all at once.
        ParallelAnimation {
            SequentialAnimation {
                NumberAnimation {
                    target: wordsImage; property: "y"
                    to: wordsImage.landedY - 40; duration: 140
                    easing.type: Easing.OutQuad
                }
                NumberAnimation {
                    target: wordsImage; property: "y"
                    to: wordsImage.landedY; duration: 140
                    easing.type: Easing.InQuad
                }
                NumberAnimation {
                    target: wordsImage; property: "y"
                    to: wordsImage.landedY - 12; duration: 90
                    easing.type: Easing.OutQuad
                }
                NumberAnimation {
                    target: wordsImage; property: "y"
                    to: wordsImage.landedY; duration: 90
                    easing.type: Easing.InQuad
                }
            }
            SequentialAnimation {
                NumberAnimation { target: wordsImage; property: "scale"; to: 1.08; duration: 60 }
                NumberAnimation { target: wordsImage; property: "scale"; to: 1.0; duration: 220; easing.type: Easing.OutBack }
            }
            SequentialAnimation {
                loops: 4
                NumberAnimation { target: shakeOffset; property: "x"; to: 14; duration: 35 }
                NumberAnimation { target: shakeOffset; property: "x"; to: -14; duration: 35 }
                NumberAnimation { target: shakeOffset; property: "x"; to: 0; duration: 30 }
            }
            SequentialAnimation {
                NumberAnimation { target: flash; property: "opacity"; to: 0.45; duration: 40 }
                NumberAnimation { target: flash; property: "opacity"; to: 0; duration: 260 }
            }
            NumberAnimation {
                target: jobCrushedCelebration; property: "burstProgress"
                from: 0.001; to: 1; duration: 1300
                easing.type: Easing.Linear
            }
        }

        // Hold while the voice says "crushed", then fade away.
        PauseAnimation {
            duration: Math.max(0, jobCrushedCelebration.showMilliseconds
                                  - jobCrushedCelebration.impactMilliseconds - 1300 - 600)
        }
        NumberAnimation {
            target: jobCrushedCelebration; property: "opacity"
            to: 0; duration: 600
        }
        ScriptAction { script: jobCrushedCelebration.stopEverything() }
    }
}
