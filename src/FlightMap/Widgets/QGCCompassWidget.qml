import QtQuick

import QGroundControl
import QGroundControl.Controls

Rectangle {
    id:     root
    width:  size
    height: size
    radius: width / 2
    color:  qgcPal.window
    border.color:   qgcPal.text
    border.width:   usedByMultipleVehicleList ? 1 : 0
    opacity:        vehicle && usedByMultipleVehicleList && !vehicle.armed ? 0.5 : 1

    property real size:                         _defaultSize
    property var  vehicle:                      null
    property bool usedByMultipleVehicleList:    false

    property real _defaultSize:                 usedByMultipleVehicleList ? ScreenTools.defaultFontPixelHeight * 3 : ScreenTools.defaultFontPixelHeight * 10
    property real _sizeRatio:                   (usedByMultipleVehicleList || ScreenTools.isTinyScreen) ? (size / _defaultSize) * 0.5 : size / _defaultSize
    property int  _fontSize:                    ScreenTools.defaultFontPointSize * _sizeRatio < 8 ? 8 : ScreenTools.defaultFontPointSize * _sizeRatio
    property real _heading:                     vehicle ? vehicle.heading.rawValue : 0
    property real _headingToHome:               vehicle ? vehicle.headingToHome.rawValue : 0
    property real _groundSpeed:                 vehicle ? vehicle.groundSpeed.rawValue : 0
    property real _headingToNextWP:             vehicle ? vehicle.headingToNextWP.rawValue : 0
    property real _courseOverGround:            vehicle ? vehicle.gps.courseOverGround.rawValue : 0
    readonly property bool _boat:              vehicle ? vehicle.boat : false
    readonly property bool _headingAvailable:  !_boat || isFinite(_heading)
    readonly property real _rotationHeading:   _headingAvailable ? _heading : 0
    property var  _flyViewSettings:             QGroundControl.settingsManager.flyViewSettings
    property bool _showAdditionalIndicators:    _flyViewSettings.showAdditionalIndicatorsCompass.value && !usedByMultipleVehicleList
    property bool _lockNoseUpCompass:           _flyViewSettings.lockNoseUpCompass.value && !usedByMultipleVehicleList

    function showCOG(){
        if (_boat && (!isFinite(_groundSpeed) || !isFinite(_courseOverGround) ||
                      (_lockNoseUpCompass && !_headingAvailable))) {
            return false
        }
        if (_groundSpeed < 0.5) {
            return false
        } else{
            return vehicle && _showAdditionalIndicators
        }
    }

    function showHeadingHome() {
        return vehicle && _showAdditionalIndicators && !isNaN(_headingToHome) &&
                (!_boat || (isFinite(_headingToHome) && (!_lockNoseUpCompass || _headingAvailable)))
    }

    function showHeadingToNextWP() {
        return vehicle && _showAdditionalIndicators && !isNaN(_headingToNextWP) &&
                (!_boat || (isFinite(_headingToNextWP) && (!_lockNoseUpCompass || _headingAvailable)))
    }

    function translateCenterToAngleX(radius, angle) {
        return radius * Math.sin(angle * (Math.PI / 180))
    }

    function translateCenterToAngleY(radius, angle) {
        return -radius * Math.cos(angle * (Math.PI / 180))
    }

    QGCPalette { id: qgcPal; colorGroupEnabled: enabled }

    Item {
        id:             rotationParent
        objectName:     "compassRotation"
        anchors.fill:   parent
        rotation:           root._lockNoseUpCompass ? -root._rotationHeading : 0

        CompassDial {
            anchors.fill:   parent
            visible:        !usedByMultipleVehicleList
        }

        CompassHeadingIndicator {
            objectName:     "compassHeadingPointer"
            compassSize:    size
            heading:        root._rotationHeading
            visible:        root._headingAvailable
            simplified:     usedByMultipleVehicleList
        }

        Image {
            id:                 cogPointer
            objectName:         "compassCoursePointer"
            source:             "/qmlimages/cOGPointer.svg"
            mipmap:             true
            fillMode:           Image.PreserveAspectFit
            anchors.fill:       parent
            sourceSize.height:  parent.height
            visible:            showCOG()
            rotation:           root._boat && !isFinite(root._courseOverGround) ? 0 : root._courseOverGround
        }

        Image {
            id:                 nextWPPointer
            objectName:         "compassWaypointPointer"
            source:             "/qmlimages/compassDottedLine.svg"
            mipmap:             true
            fillMode:           Image.PreserveAspectFit
            anchors.fill:       parent
            sourceSize.height:  parent.height
            visible:            showHeadingToNextWP()
            rotation:           root._boat && !isFinite(root._headingToNextWP) ? 0 : root._headingToNextWP
        }

        // Launch location indicator
        Rectangle {
            width:              Math.max(label.contentWidth, label.contentHeight)
            height:             width
            color:              qgcPal.mapIndicator
            radius:             width / 2
            anchors.centerIn:   parent
            visible:            showHeadingHome()

            QGCLabel {
                id:                 label
                text:               qsTr("L")
                font.bold:          true
                color:              qgcPal.text
                anchors.centerIn:   parent
                rotation:           root._lockNoseUpCompass ? root._rotationHeading : 0
            }

            transform: Translate {
                property double _angle:        _headingToHome
                property real   _labelOffset:  root.width / 2 + ScreenTools.defaultFontPixelHeight / 2

                x: translateCenterToAngleX(_labelOffset, _angle)
                y: translateCenterToAngleY(_labelOffset, _angle)
            }
        }
    }

    QGCLabel {
        objectName:                 "compassHeadingText"
        anchors.horizontalCenter:   parent.horizontalCenter
        y:                          size * 0.74
        text:                       root.vehicle && !root.usedByMultipleVehicleList ? (root._headingAvailable ? root._heading.toFixed(0) + "°" : "—") : ""
        Accessible.name:            root._headingAvailable ? text : qsTr("Heading unavailable")
        horizontalAlignment:        Text.AlignHCenter
    }
}
