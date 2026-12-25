/*
 * Copyright (C) 2026 Open Source Robotics Foundation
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

#include <gtest/gtest.h>

#include <memory>
#include <string>

#include <gz/common/Console.hh>
#include <gz/utils/ExtraTestMacros.hh>

#include "test_config.hh"  // NOLINT(build/include)
#include "gz/gui/Application.hh"
#include "gz/gui/qt.h"

int g_argc = 1;
char* g_argv[] =
{
  reinterpret_cast<char*>(const_cast<char*>("./GzSpinBox_TEST")),
};

using namespace gz;
using namespace gui;

/// \brief Wraps a GzSpinBox the way the plugins use it: `value` is bound to
/// a model value, and the edited value is read when editing finishes.
class SpinBoxFixture
{
  /// \brief Constructor
  /// \param[in] _properties QML properties for the GzSpinBox
  /// \param[in] _model Initial model value
  public: SpinBoxFixture(const std::string &_properties, double _model)
  {
    QQmlComponent component(App()->Engine());
    component.setData(QByteArray::fromStdString(R"(
        import QtQuick
        import "qrc:/qml"
        Item {
          property real model: )" + std::to_string(_model) + R"(
          property real sent: -1
          property int sentCount: 0
          property alias decimals: box.decimals
          property alias value: box.value
          GzSpinBox {
            id: box
            objectName: "box"
            value: parent.model
            onEditingFinished: { parent.sent = value; parent.sentCount++ }
            )" + _properties + R"(
          }
        })"), QUrl());
    this->root.reset(component.create());
    EXPECT_NE(nullptr, this->root) << component.errorString().toStdString();

    // The Qt Quick Controls SpinBox is the child with an "up" button
    for (auto *child : this->root->findChild<QQuickItem *>("box")->childItems())
    {
      if (child->property("up").isValid())
        this->spinBox = child;
    }
    EXPECT_NE(nullptr, this->spinBox);
  }

  /// \brief Text shown to the user, without group separators
  public: std::string Text() const
  {
    auto text = this->TextItem()->property("text").toString();
    return text.remove(',').toStdString();
  }

  /// \brief Press a key on the spin box
  public: void Key(Qt::Key _key)
  {
    QKeyEvent press(QEvent::KeyPress, _key, Qt::NoModifier);
    QCoreApplication::sendEvent(this->spinBox, &press);
    QKeyEvent release(QEvent::KeyRelease, _key, Qt::NoModifier);
    QCoreApplication::sendEvent(this->spinBox, &release);
  }

  /// \brief Replace the text and commit it, as Return does
  public: void Type(const QString &_text)
  {
    this->TextItem()->setProperty("text", _text);
    QMetaObject::invokeMethod(this->TextItem(), "editingFinished");
    this->Key(Qt::Key_Return);
  }

  public: double Sent() const
  {
    return this->root->property("sent").toDouble();
  }

  public: int SentCount() const
  {
    return this->root->property("sentCount").toInt();
  }

  private: QQuickItem *TextItem() const
  {
    return this->spinBox->property("contentItem").value<QQuickItem *>();
  }

  public: std::unique_ptr<QObject> root;
  private: QQuickItem *spinBox{nullptr};
};

/// \brief Properties of the spin boxes in GzPose and GzVector3
const char kPose[] =
    "minimumValue: -Number.MAX_VALUE; maximumValue: Number.MAX_VALUE;"
    "decimals: 6";

/////////////////////////////////////////////////
TEST(GzSpinBoxTest, GZ_UTILS_TEST_DISABLED_ON_WIN32(Step))
{
  common::Console::SetVerbosity(4);
  Application app(g_argc, g_argv, WindowType::kDialog);

  SpinBoxFixture box(kPose, 1.234567);
  EXPECT_EQ("1.234567", box.Text());

  box.Key(Qt::Key_Up);
  EXPECT_DOUBLE_EQ(2.234567, box.Sent());
  EXPECT_EQ("2.234567", box.Text());
  EXPECT_EQ(1, box.SentCount());

  box.Key(Qt::Key_Down);
  box.Key(Qt::Key_Down);
  EXPECT_DOUBLE_EQ(0.234567, box.Sent());
  EXPECT_EQ(3, box.SentCount());

  // The binding to the model survives the edits
  box.root->setProperty("model", 7.5);
  EXPECT_EQ("7.500000", box.Text());
}

/////////////////////////////////////////////////
// The Qt SpinBox keeps an int, so value * 10^decimals may not fit
TEST(GzSpinBoxTest, GZ_UTILS_TEST_DISABLED_ON_WIN32(LargeValues))
{
  common::Console::SetVerbosity(4);
  Application app(g_argc, g_argv, WindowType::kDialog);

  for (double sign : {1.0, -1.0})
  {
    SpinBoxFixture box(kPose, sign * 5000.25);
    EXPECT_DOUBLE_EQ(sign * 5000.25, std::stod(box.Text()));

    box.Key(sign > 0 ? Qt::Key_Up : Qt::Key_Down);
    EXPECT_DOUBLE_EQ(sign * 5001.25, box.Sent());
    EXPECT_DOUBLE_EQ(sign * 5001.25, std::stod(box.Text()));

    // After a resize, as GzPose does
    box.root->setProperty("decimals", 2);
    box.root->setProperty("decimals", 6);
    box.Key(sign > 0 ? Qt::Key_Up : Qt::Key_Down);
    EXPECT_DOUBLE_EQ(sign * 5002.25, box.Sent());

    // Small values get all the decimals back
    box.root->setProperty("model", 1.234567);
    EXPECT_EQ("1.234567", box.Text());
  }

  // Step across the point where 6 decimals stop fitting, and back
  SpinBoxFixture box(kPose, 2145.5);
  for (int i = 1; i <= 4; ++i)
  {
    box.Key(Qt::Key_Up);
    EXPECT_DOUBLE_EQ(2145.5 + i, box.Sent());
    EXPECT_DOUBLE_EQ(2145.5 + i, std::stod(box.Text()));
  }
  for (int i = 3; i >= 0; --i)
  {
    box.Key(Qt::Key_Down);
    EXPECT_DOUBLE_EQ(2145.5 + i, box.Sent());
  }
  EXPECT_EQ(8, box.SentCount());
}

/////////////////////////////////////////////////
TEST(GzSpinBoxTest, GZ_UTILS_TEST_DISABLED_ON_WIN32(Typed))
{
  common::Console::SetVerbosity(4);
  Application app(g_argc, g_argv, WindowType::kDialog);

  SpinBoxFixture box(kPose, 500);
  int count = 0;
  // 500 with 6 decimals and 5000 with 5 are the same int
  for (double typed : {5000.0, 500.0, 1.234567, -123456.75, 2.5})
  {
    box.Type(QString::number(typed, 'f', 6));
    EXPECT_DOUBLE_EQ(typed, box.Sent());
    EXPECT_DOUBLE_EQ(typed, std::stod(box.Text()));
    EXPECT_EQ(++count, box.SentCount());
  }

  // Committing the same value again isn't an edit
  box.Type("2.5");
  EXPECT_EQ(count, box.SentCount());

  // Typed values are still limited
  SpinBoxFixture limited(
      "minimumValue: -10; maximumValue: 9000; decimals: 6", 1);
  limited.Type("9500");
  EXPECT_DOUBLE_EQ(9000, limited.Sent());
  EXPECT_DOUBLE_EQ(9000, std::stod(limited.Text()));
  limited.Key(Qt::Key_Up);
  EXPECT_DOUBLE_EQ(9000, limited.Sent());
  EXPECT_EQ(1, limited.SentCount());
}

/////////////////////////////////////////////////
// GzPose shows fewer decimals while the card is narrow
TEST(GzSpinBoxTest, GZ_UTILS_TEST_DISABLED_ON_WIN32(ChangeDecimals))
{
  common::Console::SetVerbosity(4);
  Application app(g_argc, g_argv, WindowType::kDialog);

  for (const std::string &properties : {std::string(kPose),
      std::string("minimumValue: -100; maximumValue: 100; decimals: 6")})
  {
    SpinBoxFixture box(properties, 1.234567);
    for (int decimals : {2, 0, 4, 6})
    {
      box.root->setProperty("decimals", decimals);
      EXPECT_EQ(QString::number(1.234567, 'f', decimals).toStdString(),
          box.Text());
    }
    EXPECT_EQ(0, box.SentCount());
    EXPECT_DOUBLE_EQ(1.234567, box.root->property("value").toDouble());

    box.Key(Qt::Key_Up);
    EXPECT_DOUBLE_EQ(2.234567, box.Sent());
  }
}

/////////////////////////////////////////////////
TEST(GzSpinBoxTest, GZ_UTILS_TEST_DISABLED_ON_WIN32(Rounding))
{
  common::Console::SetVerbosity(4);
  Application app(g_argc, g_argv, WindowType::kDialog);

  // 0.29 * 100 is 28.999999999999996
  SpinBoxFixture box("decimals: 2; stepSize: 0.01", 0.29);
  EXPECT_EQ("0.29", box.Text());
  box.Key(Qt::Key_Up);
  EXPECT_DOUBLE_EQ(0.3, box.Sent());
}
