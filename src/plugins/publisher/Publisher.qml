/*
 * Copyright (C) 2018 Open Source Robotics Foundation
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
*/
import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Layouts 1.3
import gz.gui 1.0

Rectangle {
  id: publisher
  color: "transparent"
  Layout.minimumWidth: 250
  Layout.minimumHeight: 375
  anchors.fill: parent

  property int tooltipDelay: 500
  property int tooltipTimeout: 1000

  ColumnLayout {
    anchors.fill: parent
    anchors.margins: 10

    Label {
      text: "Message type"
    }

    TextField {
      id: msgTypeField
      text: _Publisher.msgType
      selectByMouse: true
      Layout.fillWidth: true
    }

    Label {
      text: "Topic"
    }

    TextField {
      id: topicField
      text: _Publisher.topic
      selectByMouse: true
      Layout.fillWidth: true
    }

    Label {
      text: "Message"
    }

    TextArea {
      id: msgDataField
      text: _Publisher.msgData
      selectByMouse: true
      Layout.fillWidth: true
    }

    Label {
      text: "Frequency (Hz)"
      ToolTip.visible: ma.containsMouse
      ToolTip.delay: tooltipDelay
      ToolTip.timeout: tooltipTimeout
      ToolTip.text: qsTr("Set to zero to publish once")

      MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
      }
    }

    GzSpinBox {
      id: frequencyField
      objectName: "frequencyField"
      Layout.fillWidth: true
      value: _Publisher.frequency
      maximumValue: 10000.0
      minimumValue: 0.0
      decimals: 2
      onEditingFinished: _Publisher.frequency = value
    }

    Switch {
      objectName: "publishSwitch"
      text: qsTr("Publish")
      onToggled: {

        // Is there a way to 2-way bind properties, or is this needed?
        _Publisher.msgType = msgTypeField.text
        _Publisher.topic = topicField.text
        _Publisher.msgData = msgDataField.text

        _Publisher.OnPublish(checked);
      }
      ToolTip.visible: hovered
      ToolTip.delay: tooltipDelay
      ToolTip.timeout: tooltipTimeout
      ToolTip.text: checked ? qsTr("Stop publishing") : qsTr("Start publishing")
    }
  }
}
