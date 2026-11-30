#include "phone-tests.h"

#include <cmath>
#include <string>
#include <vector>

#include "ns3/constant-position-mobility-model.h"
#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/double.h"
#include "ns3/enum.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/ipv4-address-helper.h"
#include "ns3/random-walk-2d-mobility-model.h"
#include "ns3/rectangle.h"
#include "ns3/simple-channel.h"
#include "ns3/simple-net-device.h"
#include "ns3/simulator.h"
#include "ns3/string.h"
#include "ns3/wifi-helper.h"
#include "ns3/yans-wifi-helper.h"

#include "ns3/body-shadowing-loss-model.h"
#include "ns3/home-charging-mobility-model.h"

#include "../examples/simulation-params.h"

using namespace ns3;
using namespace rhpman;

namespace {

std::pair<SimulationParameters, bool> Parse(std::vector<std::string> args) {
  args.insert(args.begin(), "rhpman-example");
  std::vector<char*> argv;
  for (auto& arg : args) {
    argv.push_back(arg.data());
  }
  argv.push_back(nullptr);
  return SimulationParameters::parse(static_cast<int>(args.size()), argv.data());
}

Ptr<MobilityModel> At(double x, double y) {
  Ptr<ConstantPositionMobilityModel> m = CreateObject<ConstantPositionMobilityModel>();
  m->SetPosition(Vector(x, y, 1.5));
  return m;
}

}  // namespace

// ================================================
//  body shadowing
// ================================================

BodyLossShape::BodyLossShape() : TestCase("body loss is 0 on the exposed side, max behind") {}

void BodyLossShape::DoRun() {
  const double max = 10;
  NS_TEST_EXPECT_MSG_EQ_TOL(BodyShadowingLossModel::EndpointLoss(0, max), 0, 1e-12, "facing");
  NS_TEST_EXPECT_MSG_EQ_TOL(
      BodyShadowingLossModel::EndpointLoss(M_PI / 3, max),
      0,
      1e-12,
      "60 deg");
  NS_TEST_EXPECT_MSG_EQ_TOL(BodyShadowingLossModel::EndpointLoss(M_PI / 2, max), 0, 1e-12, "side");
  NS_TEST_EXPECT_MSG_EQ_TOL(
      BodyShadowingLossModel::EndpointLoss(3 * M_PI / 4, max),
      max / 2,
      1e-9,
      "half way into the shadow");
  NS_TEST_EXPECT_MSG_EQ_TOL(BodyShadowingLossModel::EndpointLoss(M_PI, max), max, 1e-9, "behind");
  NS_TEST_EXPECT_MSG_EQ_TOL(BodyShadowingLossModel::EndpointLoss(-M_PI, max), max, 1e-9, "-180");
  NS_TEST_EXPECT_MSG_EQ_TOL(
      BodyShadowingLossModel::EndpointLoss(-3 * M_PI / 4, max),
      BodyShadowingLossModel::EndpointLoss(3 * M_PI / 4, max),
      1e-12,
      "symmetric left and right");
  NS_TEST_EXPECT_MSG_EQ_TOL(
      BodyShadowingLossModel::EndpointLoss(2 * M_PI, max),
      0,
      1e-9,
      "angles wrap");

  std::vector<double> angles;
  NS_TEST_EXPECT_MSG_EQ(BodyShadowingLossModel::ParseAngles("90, -90,0,180", angles), true, "ok");
  NS_TEST_EXPECT_MSG_EQ(angles.size(), 4u, "four angles");
  NS_TEST_EXPECT_MSG_EQ_TOL(angles[1], -M_PI / 2, 1e-12, "degrees to radians");
  NS_TEST_EXPECT_MSG_EQ(BodyShadowingLossModel::ParseAngles("", angles), false, "empty");
  NS_TEST_EXPECT_MSG_EQ(BodyShadowingLossModel::ParseAngles("90,x", angles), false, "not a number");
}

BodyLossLink::BodyLossLink() : TestCase("body loss of a link is reciprocal") {}

void BodyLossLink::DoRun() {
  Ptr<BodyShadowingLossModel> body = CreateObject<BodyShadowingLossModel>();
  body->SetAttribute("MaxLoss", DoubleValue(10));
  Ptr<MobilityModel> a = At(0, 0);
  Ptr<MobilityModel> b = At(10, 0);
  // a faces +x with the phone in front, b is in front of it
  body->SetOrientation(a, 0, 0);
  // b also faces +x, a is directly behind b's front pocket
  body->SetOrientation(b, 0, 0);

  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetLoss(a, b), 10, 1e-9, "only b's body is in between");
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetLoss(b, a), body->GetLoss(a, b), 1e-12, "reciprocal");
  NS_TEST_EXPECT_MSG_EQ_TOL(body->CalcRxPower(0, a, b), -10, 1e-9, "rx power drops by the loss");
  NS_TEST_EXPECT_MSG_EQ_TOL(body->CalcRxPower(0, b, a), -10, 1e-9, "same the other way");

  // turn b around: both phones exposed to each other
  body->SetOrientation(b, M_PI, 0);
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetLoss(a, b), 0, 1e-9, "face to face, front pockets");

  // both back pockets facing each other's back: both bodies in between
  body->SetOrientation(a, 0, M_PI);
  body->SetOrientation(b, M_PI, M_PI);
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetLoss(a, b), 20, 1e-9, "both bodies block");

  // left hip pocket (a faces +y): b is to the side, exposed edge of the shadow
  body->SetOrientation(a, 0, M_PI / 2);
  body->SetOrientation(b, M_PI, 0);
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetLoss(a, b), 0, 1e-9, "side on, not shadowed");
}

BodyLossStationaryKeepsHeading::BodyLossStationaryKeepsHeading()
    : TestCase("a stationary node keeps its last heading") {}

void BodyLossStationaryKeepsHeading::DoRun() {
  Ptr<BodyShadowingLossModel> body = CreateObject<BodyShadowingLossModel>();
  Ptr<ConstantVelocityMobilityModel> a = CreateObject<ConstantVelocityMobilityModel>();
  a->SetPosition(Vector(0, 0, 1.5));
  body->SetOrientation(a, 1.0, M_PI / 2);

  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetHeading(a), 1.0, 1e-12, "initial heading before moving");
  a->SetVelocity(Vector(0, 2, 0));
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetHeading(a), M_PI / 2, 1e-12, "heading follows the velocity");
  a->SetVelocity(Vector(0, 0, 0));
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetHeading(a), M_PI / 2, 1e-12, "kept while standing still");
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetPocketAngle(a), M_PI / 2, 1e-12, "pocket never changes");
  a->SetVelocity(Vector(-1, 0, 0));
  NS_TEST_EXPECT_MSG_EQ_TOL(std::fabs(body->GetHeading(a)), M_PI, 1e-12, "turns with the node");

  // unknown nodes get a pocket from PocketAngles
  body->SetAttribute("PocketAngles", StringValue("135"));
  Ptr<MobilityModel> b = At(5, 5);
  NS_TEST_EXPECT_MSG_EQ_TOL(body->GetPocketAngle(b), 135 * M_PI / 180, 1e-12, "drawn pocket");
}

BodyLossParamValidation::BodyLossParamValidation()
    : TestCase("--bodyLoss needs the realistic radio and a non negative value") {}

void BodyLossParamValidation::DoRun() {
  auto [def, ok] = Parse({});
  NS_TEST_ASSERT_MSG_EQ(ok, true, "defaults parse");
  NS_TEST_EXPECT_MSG_EQ(def.bodyLoss, 0.0, "off by default");
  auto [real, realOk] = Parse({"--radioModel=realistic", "--bodyLoss=10"});
  NS_TEST_EXPECT_MSG_EQ(realOk, true, "realistic radio with body loss");
  NS_TEST_EXPECT_MSG_EQ(real.bodyLoss, 10.0, "value kept");
  NS_TEST_EXPECT_MSG_EQ(Parse({"--bodyLoss=10"}).second, false, "disk radio has no body");
  NS_TEST_EXPECT_MSG_EQ(
      Parse({"--radioModel=realistic", "--bodyLoss=-1"}).second,
      false,
      "negative loss rejected");
}

// ================================================
//  charging
// ================================================

namespace {

/// A random walk that always walks along +x at the given speed (deterministic),
/// one of the models the wrapper is used with in the simulation.
Ptr<MobilityModel> StraightWalk(double speed) {
  Ptr<RandomWalk2dMobilityModel> walk = CreateObject<RandomWalk2dMobilityModel>();
  walk->SetAttribute("Bounds", RectangleValue(Rectangle(-1e4, 1e4, -1e4, 1e4)));
  walk->SetAttribute("Mode", EnumValue(RandomWalk2dMobilityModel::MODE_TIME));
  walk->SetAttribute("Time", TimeValue(Seconds(1e5)));
  walk->SetAttribute(
      "Speed",
      StringValue("ns3::ConstantRandomVariable[Constant=" + std::to_string(speed) + "]"));
  walk->SetAttribute("Direction", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
  return walk;
}

}  // namespace

HomeMobilityGoHomeAndResume::HomeMobilityGoHomeAndResume()
    : TestCase("the home mobility wrapper walks home, waits and resumes from home") {}

void HomeMobilityGoHomeAndResume::DoRun() {
  Ptr<HomeChargingMobilityModel> m = CreateObject<HomeChargingMobilityModel>();
  m->SetInner(StraightWalk(1));
  m->SetPosition(Vector(0, 0, 1.5));
  m->Initialize();
  NS_TEST_EXPECT_MSG_EQ(m->GetHome(), Vector(0, 0, 1.5), "home is the initial position");

  bool arrived = false;
  std::vector<Vector> pos;
  std::vector<Vector> vel;
  auto sample = [&]() {
    pos.push_back(m->GetPosition());
    vel.push_back(m->GetVelocity());
  };
  Simulator::Schedule(Seconds(10), [&]() {
    m->GoHome(2, Callback<void>([&]() { arrived = true; }));
  });
  for (double t : {12.0, 20.0, 25.0, 35.0}) Simulator::Schedule(Seconds(t), sample);
  Simulator::Schedule(Seconds(30), [&]() { m->Resume(); });
  Simulator::Stop(Seconds(40));
  Simulator::Run();

  NS_TEST_ASSERT_MSG_EQ(pos.size(), 4u, "samples");
  NS_TEST_EXPECT_MSG_EQ_TOL(pos[0].x, 6, 1e-9, "walking home from x = 10 at 2 m/s");
  NS_TEST_EXPECT_MSG_EQ_TOL(vel[0].x, -2, 1e-9, "towards home");
  NS_TEST_EXPECT_MSG_EQ(arrived, true, "arrival callback");
  NS_TEST_EXPECT_MSG_EQ(pos[1], Vector(0, 0, 1.5), "at home");
  NS_TEST_EXPECT_MSG_EQ(vel[1], Vector(0, 0, 0), "standing still");
  NS_TEST_EXPECT_MSG_EQ(pos[2], Vector(0, 0, 1.5), "still at home");
  NS_TEST_EXPECT_MSG_EQ(vel[2], Vector(0, 0, 0), "still standing");
  NS_TEST_EXPECT_MSG_EQ_TOL(pos[3].x, 5, 1e-9, "moves on from home, not from where it was");
  NS_TEST_EXPECT_MSG_EQ_TOL(vel[3].x, 1, 1e-9, "inner model moves it again");
  Simulator::Destroy();
}
