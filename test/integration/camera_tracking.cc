/*
 * Copyright (C) 2021 Open Source Robotics Foundation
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

#include <gz/msgs/boolean.pb.h>
#include <gz/msgs/cameratrack.pb.h>
#include <gz/msgs/pose.pb.h>
#include <gz/msgs/stringmsg.pb.h>
#include <gz/msgs/vector3d.pb.h>

#include <gz/common/Console.hh>
#include <gz/math/Pose3.hh>

#include <gz/msgs/Utility.hh>
#include <gz/rendering/Camera.hh>
#include <gz/rendering/RenderEngine.hh>
#include <gz/rendering/RenderingIface.hh>
#include <gz/rendering/Scene.hh>
#include <gz/transport/Node.hh>
#include <gz/utils/ExtraTestMacros.hh>

#include <QQuickWindow>

#include "test_config.hh"  // NOLINT(build/include)
#include "gz/gui/Application.hh"
#include "gz/gui/GuiEvents.hh"
#include "gz/gui/Plugin.hh"
#include "gz/gui/MainWindow.hh"

int g_argc = 1;
char* g_argv[] =
{
  reinterpret_cast<char*>(const_cast<char*>("./camera_tracking")),
};

using namespace gz;
using namespace gui;
using namespace std::chrono_literals;

/////////////////////////////////////////////////
TEST(MinimalSceneTest, GZ_UTILS_TEST_ENABLED_ONLY_ON_LINUX(Config))
{
  common::Console::SetVerbosity(4);

  Application app(g_argc, g_argv);
  app.AddPluginPath(std::string(PROJECT_BINARY_PATH) + "/lib");

  // Load plugins
  const char *pluginStr =
    "<plugin filename=\"MinimalScene\">"
      "<engine>ogre2</engine>"
      "<scene>banana</scene>"
      "<ambient_light>1.0 0 0</ambient_light>"
      "<background_color>0 1 0</background_color>"
      "<camera_pose>1 2 3 0 0 0</camera_pose>"
    "</plugin>";

  tinyxml2::XMLDocument pluginDoc;
  pluginDoc.Parse(pluginStr);
  EXPECT_TRUE(app.LoadPlugin("MinimalScene",
      pluginDoc.FirstChildElement("plugin")));

  pluginStr =
    "<plugin filename=\"CameraTracking\">"
    "</plugin>";

  pluginDoc.Parse(pluginStr);
  EXPECT_TRUE(app.LoadPlugin("CameraTracking",
      pluginDoc.FirstChildElement("plugin")));

  // Get main window
  auto win = app.findChild<MainWindow *>();
  ASSERT_NE(nullptr, win);

  // Get plugin
  auto plugins = win->findChildren<Plugin *>();
  EXPECT_EQ(plugins.size(), 2);

  auto plugin = plugins[0];
  EXPECT_EQ(plugin->Title(), "3D Scene");

  plugin = plugins[1];
  EXPECT_EQ(plugin->Title(), "Camera tracking");

  // Show, but don't exec, so we don't block
  win->QuickWindow()->show();

  // Get camera pose
  std::mutex poseMutex;
  msgs::Pose poseMsg;
  auto poseCb = std::function<void(const msgs::Pose &)>(
      [&](const auto &_msg)
      {
        std::unique_lock<std::mutex> lk(poseMutex);
        poseMsg = _msg;
      });

  transport::Node node;
  ASSERT_TRUE(node.Subscribe("/gui/camera/pose", poseCb));

  int sleep = 0;
  int maxSleep = 30;
  while (sleep++ < maxSleep)
  {
    std::this_thread::sleep_for(100ms);
    QCoreApplication::processEvents();

    std::unique_lock<std::mutex> lk(poseMutex);
    if (poseMsg.has_position())
    {
      break;
    }
  }

  // Unsubscribe from updates
  node.Unsubscribe("/gui/camera/pose");
  EXPECT_LT(sleep, maxSleep);
  EXPECT_TRUE(poseMsg.has_position());
  EXPECT_TRUE(poseMsg.has_orientation());

  auto engine = rendering::engine("ogre2");
  ASSERT_NE(nullptr, engine);

  auto scene = engine->SceneByName("banana");
  ASSERT_NE(nullptr, scene);

  auto root = scene->RootVisual();
  ASSERT_NE(nullptr, root);

  auto camera = std::dynamic_pointer_cast<rendering::Camera>(
      root->ChildByIndex(0));
  ASSERT_NE(nullptr, camera);

  EXPECT_EQ(camera->WorldPose(), msgs::Convert(poseMsg));
  EXPECT_EQ(math::Pose3d(1, 2, 3, 0, 0, 0), msgs::Convert(poseMsg));

  // Add object to be tracked
  auto trackedVis = scene->CreateVisual("track_me");
  ASSERT_NE(nullptr, trackedVis);
  trackedVis->SetWorldPose({100, 100, 100, 0, 0, 0});

  // Move to
  msgs::StringMsg req;
  msgs::Boolean rep;

  req.set_data("track_me");

  bool result;
  unsigned int timeout = 2000;
  bool executed = node.Request("/gui/move_to", req, timeout, rep, result);
  EXPECT_TRUE(executed);
  EXPECT_TRUE(result);
  EXPECT_TRUE(rep.data());

  sleep = 0;
  while (abs(camera->WorldPose().Pos().X() - 100) > 10 && sleep++ < maxSleep)
  {
    std::this_thread::sleep_for(100ms);
    QCoreApplication::processEvents();
  }
  EXPECT_LT(sleep, maxSleep);

  EXPECT_GT(10, abs(camera->WorldPose().Pos().X() - 100));
  EXPECT_GT(10, abs(camera->WorldPose().Pos().Y() - 100));
  EXPECT_GT(10, abs(camera->WorldPose().Pos().Z() - 100));

  // Move target object to new position
  trackedVis->SetWorldPose({130, 130, 130, 0, 0, 0});

  // Follow
  auto trackPub = node.Advertise<gz::msgs::CameraTrack>("/gui/track");
  msgs::CameraTrack trackMsg;
  trackMsg.set_track_mode(msgs::CameraTrack::FOLLOW);
  trackMsg.mutable_follow_target()->set_name("track_me");
  trackPub.Publish(trackMsg);

  trackMsg.mutable_follow_offset()->set_x(1);
  trackMsg.mutable_follow_offset()->set_y(1);
  trackMsg.mutable_follow_offset()->set_z(1);
  trackPub.Publish(trackMsg);

  // Many update loops to process many events
  maxSleep = 600;
  for (auto it : {150.0, 200.0})
  {
    // Move target
    trackedVis->SetWorldPose({it, it, it, 0, 0, 0});

    // Check camera moved
    sleep = 0;
    while (abs(camera->WorldPose().Pos().X() - it) > 10 &&
        sleep++ < maxSleep)
    {
      std::this_thread::sleep_for(10ms);
      QCoreApplication::processEvents();
    }
    EXPECT_LT(sleep, maxSleep);

    EXPECT_GT(10, abs(camera->WorldPose().Pos().X() - it));
    EXPECT_GT(10, abs(camera->WorldPose().Pos().Y() - it));
    EXPECT_GT(10, abs(camera->WorldPose().Pos().Z() - it));
  }
}

/////////////////////////////////////////////////
TEST(CameraTrackingTest, LoadConfig)
{
  common::Console::SetVerbosity(4);

  Application app(g_argc, g_argv);
  app.AddPluginPath(std::string(PROJECT_BINARY_PATH) + "/lib");

  // Load the scene plugin.
  const char *pluginStr =
    "<plugin filename=\"MinimalScene\">"
      "<engine>ogre2</engine>"
      "<scene>banana</scene>"
      "<camera_pose>0 0 10 0 0 0</camera_pose>"
    "</plugin>";

  tinyxml2::XMLDocument pluginDoc;
  pluginDoc.Parse(pluginStr);
  ASSERT_TRUE(app.LoadPlugin("MinimalScene",
      pluginDoc.FirstChildElement("plugin")));

  // Load CameraTracking with the legacy camera_follow configuration.
  pluginStr =
    "<plugin filename=\"CameraTracking\">"
      "<camera_follow>"
        "<target>track_me</target>"
        "<offset>1 2 3</offset>"
        "<p_gain>0.25</p_gain>"
        "<world_frame>true</world_frame>"
      "</camera_follow>"
    "</plugin>";

  pluginDoc.Parse(pluginStr);
  ASSERT_TRUE(app.LoadPlugin("CameraTracking",
      pluginDoc.FirstChildElement("plugin")));

  auto win = app.findChild<MainWindow *>();
  ASSERT_NE(nullptr, win);

  // Show, but don't exec, so we don't block.
  win->QuickWindow()->show();

  auto engine = rendering::engine("ogre2");
  ASSERT_NE(nullptr, engine);

  auto scene = engine->SceneByName("banana");
  ASSERT_NE(nullptr, scene);

  auto root = scene->RootVisual();
  ASSERT_NE(nullptr, root);

  auto camera = std::dynamic_pointer_cast<rendering::Camera>(
      root->ChildByIndex(0));
  ASSERT_NE(nullptr, camera);

  // The target does not exist yet. The plugin should wait for it.
  EXPECT_EQ(nullptr, scene->NodeByName("track_me"));

  // Let the plugin initialize and process the initial configuration.
  for (int i = 0; i < 30; ++i)
  {
    std::this_thread::sleep_for(100ms);
    QCoreApplication::processEvents();
  }

  // Add the target after CameraTracking has been initialized.
  auto trackedVis = scene->CreateVisual("track_me");
  ASSERT_NE(nullptr, trackedVis);
  trackedVis->SetWorldPose({100, 100, 100, 0, 0, 0});

  // CameraTracking should find the target and start following it using
  // the configuration loaded from XML.
  int sleep = 0;
  const int maxSleep = 600;

  while (abs(camera->WorldPose().Pos().X() - 101) > 10 &&
      sleep++ < maxSleep)
  {
    std::this_thread::sleep_for(10ms);
    QCoreApplication::processEvents();
  }

  EXPECT_LT(sleep, maxSleep);

  // The camera should be close to the target plus the configured offset.
  EXPECT_LT(abs(camera->WorldPose().Pos().X() - 101), 10);
  EXPECT_LT(abs(camera->WorldPose().Pos().Y() - 102), 10);
  EXPECT_LT(abs(camera->WorldPose().Pos().Z() - 103), 10);

  // Move the target and verify that the camera continues following it.
  trackedVis->SetWorldPose({150, 150, 150, 0, 0, 0});

  sleep = 0;
  while (abs(camera->WorldPose().Pos().X() - 151) > 10 &&
      sleep++ < maxSleep)
  {
    std::this_thread::sleep_for(10ms);
    QCoreApplication::processEvents();
  }

  EXPECT_LT(sleep, maxSleep);

  EXPECT_LT(abs(camera->WorldPose().Pos().X() - 151), 10);
  EXPECT_LT(abs(camera->WorldPose().Pos().Y() - 152), 10);
  EXPECT_LT(abs(camera->WorldPose().Pos().Z() - 153), 10);
}
