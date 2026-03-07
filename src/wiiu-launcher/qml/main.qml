import QtQuick 2.15
import QtQuick.Controls 2.15

ApplicationWindow {
    id: root
    visible: true
    width: 1920
    height: 1080
    color: "#1a1a1a"  // Dark background (Wii U style)
    
    title: "CafeOS - Wii U Game Launcher"
    
    // Background with gradient
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#1a1a1a" }
            GradientStop { position: 1.0; color: "#0d0d0d" }
        }
    }
    
    // Top bar
    Rectangle {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 80
        color: "#252525"
        
        Row {
            anchors.left: parent.left
            anchors.leftMargin: 40
            anchors.verticalCenter: parent.verticalCenter
            spacing: 20
            
            // Wii U logo placeholder
            Text {
                text: "Wii U"
                font.pixelSize: 36
                font.bold: true
                color: "#00a8e1"
            }
            
            Text {
                text: "CafeOS Emulator"
                font.pixelSize: 28
                color: "#ffffff"
            }
        }
        
        // Status message
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 40
            anchors.verticalCenter: parent.verticalCenter
            text: gameManager.statusMessage
            font.pixelSize: 18
            color: "#aaaaaa"
        }
        
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            color: "#00a8e1"
        }
    }
    
    // Main content area
    Item {
        anchors.top: topBar.bottom
        anchors.bottom: bottomBar.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 40
        
        // Game grid
        GridView {
            id: gameGrid
            anchors.fill: parent
            anchors.margins: 20
            
            cellWidth: 320
            cellHeight: 420
            
            model: gameManager.gameModel
            currentIndex: gameManager.selectedIndex
            
            focus: true
            
            delegate: Item {
                width: gameGrid.cellWidth
                height: gameGrid.cellHeight
                
                Rectangle {
                    id: gameTile
                    anchors.fill: parent
                    anchors.margins: 15
                    color: "#2a2a2a"
                    radius: 8
                    
                    border.width: GridView.isCurrentItem ? 3 : 0
                    border.color: "#00a8e1"
                    
                    // Scale animation
                    scale: GridView.isCurrentItem ? 1.05 : 1.0
                    Behavior on scale {
                        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                    }
                    
                    Column {
                        anchors.fill: parent
                        anchors.margins: 15
                        spacing: 10
                        
                        // Game cover art
                        Rectangle {
                            width: parent.width
                            height: 250
                            color: "#1a1a1a"
                            radius: 4
                            
                            Text {
                                anchors.centerIn: parent
                                text: model.iconPath ? "" : "🎮"
                                font.pixelSize: 80
                                color: "#555555"
                            }
                            
                            // TODO: Load actual game icon
                            Image {
                                anchors.fill: parent
                                source: model.iconPath || ""
                                fillMode: Image.PreserveAspectFit
                                visible: model.iconPath !== ""
                            }
                        }
                        
                        // Game title
                        Text {
                            width: parent.width
                            text: model.gameName
                            font.pixelSize: 20
                            font.bold: true
                            color: "#ffffff"
                            elide: Text.ElideRight
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                        }
                        
                        // Game info
                        Row {
                            width: parent.width
                            spacing: 10
                            
                            Text {
                                text: model.region
                                font.pixelSize: 14
                                color: "#aaaaaa"
                            }
                            
                            Text {
                                text: "•"
                                font.pixelSize: 14
                                color: "#555555"
                            }
                            
                            Text {
                                text: gameManager.formatSize(model.size)
                                font.pixelSize: 14
                                color: "#aaaaaa"
                            }
                        }
                        
                        // DLC/Update badges
                        Row {
                            spacing: 5
                            
                            Rectangle {
                                width: 50
                                height: 20
                                radius: 3
                                color: "#00a8e1"
                                visible: model.isDLC
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: "DLC"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: "#ffffff"
                                }
                            }
                            
                            Rectangle {
                                width: 60
                                height: 20
                                radius: 3
                                color: "#ff9900"
                                visible: model.isUpdate
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: "UPDATE"
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: "#ffffff"
                                }
                            }
                        }
                    }
                    
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            gameManager.selectedIndex = index
                            launchSelectedGame()
                        }
                    }
                }
            }
            
            // Empty state
            Text {
                anchors.centerIn: parent
                text: gameManager.isScanning ? "Scanning for games..." : "No games found\n\nPlace Wii U games (.rpx, .wud, .wux) in:\n/opt/cafeos/games"
                font.pixelSize: 24
                color: "#666666"
                horizontalAlignment: Text.AlignHCenter
                visible: gameGrid.count === 0
            }
            
            // Keyboard navigation
            Keys.onPressed: (event) => {
                if (event.key === Qt.Key_Left) {
                    gameManager.moveSelection(-1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Right) {
                    gameManager.moveSelection(1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Up) {
                    gameManager.moveSelection(-4)
                    event.accepted = true
                } else if (event.key === Qt.Key_Down) {
                    gameManager.moveSelection(4)
                    event.accepted = true
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                    launchSelectedGame()
                    event.accepted = true
                } else if (event.key === Qt.Key_R) {
                    gameManager.refreshGameList()
                    event.accepted = true
                }
            }
        }
    }
    
    // Bottom bar
    Rectangle {
        id: bottomBar
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 60
        color: "#252525"
        
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            color: "#00a8e1"
        }
        
        Row {
            anchors.centerIn: parent
            spacing: 40
            
            Text {
                text: "◀ ▶ ▲ ▼ Navigate"
                font.pixelSize: 16
                color: "#aaaaaa"
            }
            
            Text {
                text: "⏎ Launch Game"
                font.pixelSize: 16
                color: "#aaaaaa"
            }
            
            Text {
                text: "R Refresh"
                font.pixelSize: 16
                color: "#aaaaaa"
            }
            
            Text {
                text: "ESC Back to Shell"
                font.pixelSize: 16
                color: "#aaaaaa"
            }
        }
    }
    
    // Functions
    function launchSelectedGame() {
        if (gameGrid.count === 0) return
        
        var game = gameManager.gameModel.getGame(gameManager.selectedIndex)
        if (!game) return
        
        gameManager.launchGame(gameManager.selectedIndex)
        cemuBackend.launchGame(game.gamePath)
    }
    
    Component.onCompleted: {
        gameGrid.forceActiveFocus()
        gameManager.scanGames()
    }
    
    // Connections
    Connections {
        target: cemuBackend
        
        function onEmulationStarted() {
            console.log("Emulation started")
        }
        
        function onEmulationStopped() {
            console.log("Emulation stopped")
            gameGrid.forceActiveFocus()
        }
        
        function onEmulationError(error) {
            console.error("Emulation error:", error)
            // TODO: Show error dialog
        }
    }
}
