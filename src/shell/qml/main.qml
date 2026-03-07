import QtQuick 2.15
import QtQuick.Controls 2.15

ApplicationWindow {
    id: root
    visible: true
    width: 1920
    height: 1080
    color: "#d0d0d0"  // Light gray background (Wii U style)
    
    title: "CafeOS"
    
    // Background
    Rectangle {
        anchors.fill: parent
        color: "#d0d0d0"
        
        // Subtle gradient overlay
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#10ffffff" }
                GradientStop { position: 1.0; color: "#10000000" }
            }
        }
    }
    
    // Top bar
    Rectangle {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 80
        color: "#f5f5f5"
        
        // CafeOS logo
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 40
            anchors.verticalCenter: parent.verticalCenter
            text: "CafeOS"
            font.pixelSize: 36
            font.bold: true
            color: "#333333"
        }
        
        // Time display
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 40
            anchors.verticalCenter: parent.verticalCenter
            text: shellController.currentTime
            font.pixelSize: 32
            color: "#333333"
        }
        
        // Bottom border
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            color: "#cccccc"
        }
    }
    
    // Application grid
    GridView {
        id: appGrid
        anchors.top: topBar.bottom
        anchors.bottom: bottomBar.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 60
        
        cellWidth: 280
        cellHeight: 280
        
        model: shellController.appModel
        currentIndex: shellController.selectedIndex
        
        focus: true
        
        delegate: Item {
            width: appGrid.cellWidth
            height: appGrid.cellHeight
            
            Rectangle {
                id: appTile
                anchors.fill: parent
                anchors.margins: 20
                color: "#ffffff"
                radius: 12
                
                border.width: GridView.isCurrentItem ? 4 : 0
                border.color: "#0099ff"
                
                // Shadow effect
                layer.enabled: true
                layer.effect: DropShadow {
                    transparentBorder: true
                    horizontalOffset: 0
                    verticalOffset: GridView.isCurrentItem ? 8 : 4
                    radius: GridView.isCurrentItem ? 16 : 8
                    samples: 17
                    color: "#40000000"
                }
                
                // Scale animation
                scale: GridView.isCurrentItem ? 1.05 : 1.0
                Behavior on scale {
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                
                Column {
                    anchors.centerIn: parent
                    spacing: 20
                    
                    // App icon
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: model.appIcon
                        font.pixelSize: 80
                    }
                    
                    // App name
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: model.appName
                        font.pixelSize: 22
                        font.bold: true
                        color: "#333333"
                    }
                    
                    // Running indicator
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 60
                        height: 6
                        radius: 3
                        color: "#00cc00"
                        visible: model.isRunning
                    }
                }
                
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        shellController.selectedIndex = index
                        shellController.launchApp(index)
                    }
                }
            }
        }
        
        // Keyboard navigation
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Left) {
                shellController.moveSelection(-1)
                event.accepted = true
            } else if (event.key === Qt.Key_Right) {
                shellController.moveSelection(1)
                event.accepted = true
            } else if (event.key === Qt.Key_Up) {
                shellController.moveSelection(-4)
                event.accepted = true
            } else if (event.key === Qt.Key_Down) {
                shellController.moveSelection(4)
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                shellController.launchApp(shellController.selectedIndex)
                event.accepted = true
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
        color: "#f5f5f5"
        
        // Top border
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            color: "#cccccc"
        }
        
        Row {
            anchors.centerIn: parent
            spacing: 40
            
            Text {
                text: "◀ ▶ Navigate"
                font.pixelSize: 18
                color: "#666666"
            }
            
            Text {
                text: "⏎ Launch"
                font.pixelSize: 18
                color: "#666666"
            }
        }
    }
    
    Component.onCompleted: {
        appGrid.forceActiveFocus()
    }
}

// DropShadow component (simplified for Qt 6)
import QtQuick 2.15

Item {
    id: dropShadow
    property bool transparentBorder: true
    property int horizontalOffset: 0
    property int verticalOffset: 4
    property int radius: 8
    property int samples: 17
    property color color: "#40000000"
}
