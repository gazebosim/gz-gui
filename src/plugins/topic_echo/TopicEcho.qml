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

Rectangle {
  id: topicEcho
  objectName: "topicEcho"
  Layout.minimumWidth: 300
  Layout.minimumHeight: 300
  color: "transparent"

  property int tooltipDelay: 500
  property int tooltipTimeout: 1000

  Column {
    anchors.fill: parent
    anchors.margins: 10

    Row {
      Column {
        Label {
          text: "Topic"
        }

        TextField {
          id: topicField
          objectName: "topicField"
          text: _TopicEcho.topic
          selectByMouse: true
        }
      }

      Switch {
        objectName: "echoSwitch"
        text: qsTr("Echo")
        onToggled: {
          _TopicEcho.topic = topicField.text
          _TopicEcho.OnEcho(checked);
        }
        ToolTip.visible: hovered
        ToolTip.delay: tooltipDelay
        ToolTip.timeout: tooltipTimeout
        ToolTip.text: checked ? qsTr("Stop echoing") : qsTr("Start echoing")
      }
    }

    Label {
      text: "Buffer"
    }

    SpinBox {
      id: bufferField
      objectName: "bufferField"
      value: 10
      onValueChanged: {
        _TopicEcho.OnBuffer(value)
      }
    }

    CheckBox {
      objectName: "pauseCheck"
      text: qsTr("Pause")
      checked: _TopicEcho.paused
      onClicked: {
        _TopicEcho.SetPaused(checked)
      }
    }

    Label {
      id: msgsLabel
      text: "Messages"
    }

    Rectangle {
      width: topicEcho.parent !== null ? topicEcho.parent.width - 20 : 50
      height: topicEcho.parent !== null ? topicEcho.parent.height - 200 : 50
      color: "transparent"

      ListView {
        id: listView
        objectName: "listView"
        clip: true
        anchors.fill: parent

        focus: true
        currentIndex: -1

        // Don't create delegates past the end of the view. Qt creates those
        // asynchronously; if Stop() clears the list while one is being
        // created, the view keeps waiting for it and warns
        // "DelegateModel::cancel: index out range" when it's destroyed.
        cacheBuffer: 0

        delegate: ItemDelegate {
          required property var model
          width: listView.width
          text: model.display
        }

        model: TopicEchoMsgList

        ScrollIndicator.vertical: ScrollIndicator {
          active: true;
          onActiveChanged: {
            active = true;
          }
        }
      }
    }
  }
}
