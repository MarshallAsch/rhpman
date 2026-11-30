#include "phone-tests.h"

// NoEnergyModelReportsFull pokes at RhpmanApp internals, see rhpman-tests.cc
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#include "../model/rhpman.h"
#undef private
#ifdef __clang__
#pragma clang diagnostic pop
#endif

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
#include "ns3/device-profiles.h"
#include "ns3/home-charging-mobility-model.h"
#include "ns3/phone-energy-helper.h"
#include "ns3/rhpman-stats.h"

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

// one profile, fixed values, used to build test configs
const std::string kProfile = R"(
profile {
  name: "test"
  weight: 1
  battery { preset: "PANASONIC_CGR18650DA_LION" design_capacity_ah: 4.0 }
  state_of_health {
    capacity { min: 0.9 max: 0.9 }
    resistance_factor { min: 1.2 max: 1.2 }
  }
  wifi { idle_a: 0.001 cca_busy_a: 0.05 rx_a: 0.06 tx_a: 0.24 }
)";

std::string Config(const std::string& profileExtra, const std::string& charge) {
  return kProfile + profileExtra + "}\n" + charge;
}

const std::string kCharge = R"(
initial_charge { fraction_high: 0.85 high { min: 0.8 max: 1.0 } low { min: 0.4 max: 0.8 } })";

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
//  device profiles
// ================================================

DeviceProfilesShippedFile::DeviceProfilesShippedFile()
    : TestCase("the shipped device profiles parse") {}

void DeviceProfilesShippedFile::DoRun() {
  SetDataDir(NS_TEST_SOURCEDIR);
  std::string path = CreateDataDirFilename("../examples/config/device-profiles.textproto");
  DeviceProfilesConfig config;
  std::string error;
  NS_TEST_ASSERT_MSG_EQ(LoadDeviceProfiles(path, config, error), true, error);
  NS_TEST_EXPECT_MSG_EQ(config.profiles.size(), 3u, "three profiles");
  NS_TEST_EXPECT_MSG_EQ(config.profiles[0].name, "typical-1yr", "majority profile first");
  NS_TEST_EXPECT_MSG_EQ_TOL(config.profiles[0].weight, 0.7, 1e-12, "70% one year old");
  NS_TEST_EXPECT_MSG_EQ_TOL(
      config.profiles[0].battery.maxCapacity,
      4.5,
      1e-9,
      "preset rescaled to the design capacity");
  NS_TEST_EXPECT_MSG_EQ_TOL(config.profiles[0].sohCapacity.min, 0.88, 1e-12, "SoH 88-92%");
  NS_TEST_EXPECT_MSG_EQ(config.profiles[0].usage.enabled, true, "screen use");
  NS_TEST_EXPECT_MSG_EQ(config.profiles[0].charging.enabled, true, "charging");
  NS_TEST_EXPECT_MSG_EQ_TOL(config.initialCharge.fractionHigh, 0.85, 1e-12, "85% high");
  NS_TEST_EXPECT_MSG_EQ_TOL(config.initialCharge.low.min, 0.4, 1e-12, "never below 40%");

  NS_TEST_EXPECT_MSG_EQ(
      LoadDeviceProfiles(path + ".missing", config, error),
      false,
      "missing file rejected");
}

DeviceProfilesRejectBadValues::DeviceProfilesRejectBadValues()
    : TestCase("bad device profiles are rejected") {}

void DeviceProfilesRejectBadValues::DoRun() {
  DeviceProfilesConfig config;
  std::string error;
  NS_TEST_ASSERT_MSG_EQ(ParseDeviceProfiles(Config("", kCharge), config, error), true, error);

  struct Bad {
    std::string text;
    std::string expect;  // must appear in the error
  };
  std::vector<Bad> bad = {
      {"profile { name: \"x\" weight: ", "syntax error"},
      {Config("", ""), "initial_charge"},
      {Config("", "") + "initial_charge { fraction_high: 1.5 high { min: 0.8 max: 1 } low { min: "
                        "0.4 max: 0.8 } }",
       "fraction_high"},
      {Config("", "") + "initial_charge { fraction_high: 0.5 high { min: 0.9 max: 0.8 } low { min: "
                        "0.4 max: 0.8 } }",
       "initial_charge.high"},
      {Config("", "") + "initial_charge { fraction_high: 0.5 high { min: 0.8 max: 1.2 } low { min: "
                        "0.4 max: 0.8 } }",
       "initial_charge.high"},
      {Config("", "") + "initial_charge { fraction_high: 0.5 high { min: 0.8 max: 1 } }",
       "initial_charge.low"},
      {Config("bogus_field: 1", kCharge), "syntax error"},
      {kCharge, "at least one profile"},
      {Config("usage { mean_on_s: 0 mean_off_s: 10 on_current_a: 1 off_current_a: 0 }", kCharge),
       "usage.mean_on_s"},
      {Config("usage { mean_on_s: 10 }", kCharge), "usage"},
      {Config(
           "charging { go_home_soc { min: 0.5 max: 0.9 } stop_soc { min: 0.8 max: 1 } "
           "walk_speed_mps: 1.4 charge_current_a: 3 }",
           kCharge),
       "go_home_soc must lie below stop_soc"},
      {Config(
           "charging { go_home_soc { min: 0.1 max: 0.2 } stop_soc { min: 0.8 max: 1 } "
           "walk_speed_mps: 0 charge_current_a: 3 }",
           kCharge),
       "walk_speed_mps"},
  };
  // edits of the base profile
  auto replaced = [](std::string from, std::string to) {
    std::string text = Config("", kCharge);
    size_t at = text.find(from);
    return text.replace(at, from.size(), to);
  };
  bad.push_back({replaced("weight: 1", "weight: -1"), "weight"});
  bad.push_back({replaced("PANASONIC_CGR18650DA_LION", "NOKIA_3310"), "unknown preset"});
  bad.push_back(
      {replaced("design_capacity_ah: 4.0", "design_capacity_ah: 0"), "design_capacity_ah"});
  bad.push_back(
      {replaced("capacity { min: 0.9 max: 0.9 }", "capacity { min: 0.9 max: 1.1 }"),
       "state_of_health.capacity"});
  bad.push_back({replaced("tx_a: 0.24", "tx_a: -0.24"), "wifi.tx_a"});
  bad.push_back({replaced("tx_a: 0.24", ""), "wifi"});
  bad.push_back(
      {replaced(
           "preset: \"PANASONIC_CGR18650DA_LION\" design_capacity_ah: 4.0",
           "full_voltage_v: 4.2"),
       "explicit battery parameter"});

  for (const auto& b : bad) {
    error.clear();
    bool ok = ParseDeviceProfiles(b.text, config, error);
    NS_TEST_EXPECT_MSG_EQ(ok, false, "accepted: " << b.text);
    NS_TEST_EXPECT_MSG_NE(
        error.find(b.expect),
        std::string::npos,
        "error '" << error << "' does not mention '" << b.expect << "'");
  }
}

InitialChargeDistribution::InitialChargeDistribution()
    : TestCase("initial charge distribution follows the config") {}

void InitialChargeDistribution::DoRun() {
  InitialChargeConfig config;
  config.fractionHigh = 0.85;
  config.high = {0.8, 1.0};
  config.low = {0.4, 0.8};
  Ptr<UniformRandomVariable> random = CreateObject<UniformRandomVariable>();
  random->SetStream(1234);

  const int draws = 20000;
  int high = 0;
  double min = 1;
  double max = 0;
  for (int i = 0; i < draws; i++) {
    double charge = DrawInitialCharge(config, random);
    min = std::min(min, charge);
    max = std::max(max, charge);
    if (charge >= 0.8) high++;
  }
  NS_TEST_EXPECT_MSG_GT_OR_EQ(min, 0.4, "never below 40%");
  NS_TEST_EXPECT_MSG_LT_OR_EQ(max, 1.0, "never above full");
  NS_TEST_EXPECT_MSG_EQ_TOL(high / double(draws), 0.85, 0.015, "85% in the high band");

  // profile shares follow the weights
  DeviceProfilesConfig profiles;
  profiles.profiles.resize(3);
  profiles.profiles[0].weight = 0.7;
  profiles.profiles[1].weight = 0.15;
  profiles.profiles[2].weight = 0.15;
  std::vector<int> count(3, 0);
  for (int i = 0; i < draws; i++) count[DrawProfile(profiles, random)]++;
  NS_TEST_EXPECT_MSG_EQ_TOL(count[0] / double(draws), 0.7, 0.015, "70% first profile");
  NS_TEST_EXPECT_MSG_EQ_TOL(count[2] / double(draws), 0.15, 0.015, "15% last profile");
}

namespace {

/// One node with an (unused) wifi device so the phone helper can install on it.
NetDeviceContainer OneWifiNode(NodeContainer& nodes) {
  nodes.Create(1);
  YansWifiPhyHelper phy;
  phy.SetChannel(YansWifiChannelHelper::Default().Create());
  WifiMacHelper mac;
  mac.SetType("ns3::AdhocWifiMac");
  WifiHelper wifi;
  wifi.SetStandard(WIFI_STANDARD_80211b);
  return wifi.Install(phy, mac, nodes);
}

}  // namespace

StateOfHealthScalesCapacity::StateOfHealthScalesCapacity()
    : TestCase("state of health scales the battery, it starts at the initial charge") {}

void StateOfHealthScalesCapacity::DoRun() {
  BatteryParameters design;
  design.maxCapacity = 4;
  design.nominalCapacity = 3.6;
  design.exponentialCapacity = 3;
  design.internalResistance = 0.05;
  design.typicalCurrent = 0.8;
  BatteryParameters aged = ApplyStateOfHealth(design, 0.9, 1.2);
  NS_TEST_EXPECT_MSG_EQ_TOL(aged.maxCapacity, 3.6, 1e-12, "capacity fades");
  NS_TEST_EXPECT_MSG_EQ_TOL(aged.nominalCapacity, 3.24, 1e-12, "curve scales with it");
  NS_TEST_EXPECT_MSG_EQ_TOL(aged.exponentialCapacity, 2.7, 1e-12, "curve scales with it");
  NS_TEST_EXPECT_MSG_EQ_TOL(aged.internalResistance, 0.06, 1e-12, "resistance grows");
  NS_TEST_EXPECT_MSG_EQ_TOL(aged.typicalCurrent, 0.8, 1e-12, "typical current unchanged");

  // a whole phone: fixed 0.9 SoH, initial charge fixed at 60%
  DeviceProfilesConfig config;
  std::string error;
  NS_TEST_ASSERT_MSG_EQ(
      ParseDeviceProfiles(
          Config(
              "",
              "initial_charge { fraction_high: 0 high { min: 0.8 max: 1 } low { min: 0.6 max: 0.6 "
              "} }"),
          config,
          error),
      true,
      error);
  NodeContainer nodes;
  NetDeviceContainer devices = OneWifiNode(nodes);
  PhoneEnergyHelper phones(config);
  phones.Install(nodes, devices);
  Ptr<energy::GenericBatteryModel> battery = phones.GetDevices()[0].battery;
  DoubleValue capacity;
  battery->GetAttribute("MaxCapacity", capacity);
  NS_TEST_EXPECT_MSG_EQ_TOL(capacity.Get(), 4.0 * 0.9, 1e-9, "4 Ah design at 90% SoH");
  NS_TEST_EXPECT_MSG_EQ_TOL(battery->GetEnergyFraction(), 60, 1e-9, "starts at 60%");
  NS_TEST_EXPECT_MSG_EQ(
      nodes.Get(0)->GetObject<energy::EnergySourceContainer>()->Get(0),
      Ptr<energy::EnergySource>(battery),
      "battery aggregated for RhpmanApp");

  Simulator::Stop(Seconds(10));
  Simulator::Run();
  NS_TEST_EXPECT_MSG_LT(battery->GetEnergyFraction(), 60, "the radio drains it");
  NS_TEST_EXPECT_MSG_GT(battery->GetEnergyFraction(), 59.9, "only a little in 10 s");
  Simulator::Destroy();
}

EnergyModelParamValidation::EnergyModelParamValidation()
    : TestCase("--energyModel accepts battery, none and phone") {}

void EnergyModelParamValidation::DoRun() {
  auto [def, ok] = Parse({});
  NS_TEST_ASSERT_MSG_EQ(ok, true, "defaults parse");
  NS_TEST_EXPECT_MSG_EQ(def.energyModel, "battery", "battery is the default");
  NS_TEST_EXPECT_MSG_EQ(Parse({"--energyModel=none"}).second, true, "none");
  auto [phone, phoneOk] = Parse({"--energyModel=phone"});
  NS_TEST_EXPECT_MSG_EQ(phoneOk, true, "phone with the default profile file");
  NS_TEST_EXPECT_MSG_EQ(phone.deviceProfileConfig.profiles.size(), 3u, "default file loaded");
  NS_TEST_EXPECT_MSG_EQ(Parse({"--energyModel=solar"}).second, false, "unknown model");
  NS_TEST_EXPECT_MSG_EQ(
      Parse({"--energyModel=phone", "--deviceProfiles=/nonexistent.textproto"}).second,
      false,
      "missing profile file");
}

NoEnergyModelReportsFull::NoEnergyModelReportsFull()
    : TestCase("a node without an energy model has full energy") {}

void NoEnergyModelReportsFull::DoRun() {
  // a node with an address (Setup reads it) but no energy source
  Ptr<Node> node = CreateObject<Node>();
  Ptr<SimpleNetDevice> device = CreateObject<SimpleNetDevice>();
  device->SetAddress(Mac48Address::Allocate());
  device->SetChannel(CreateObject<SimpleChannel>());
  node->AddDevice(device);
  InternetStackHelper internet;
  internet.Install(node);
  Ipv4AddressHelper addresses;
  addresses.SetBase("10.250.0.0", "255.255.0.0");
  addresses.Assign(NetDeviceContainer(device));

  Ptr<RhpmanApp> app = CreateObject<RhpmanApp>();
  node->AddApplication(app);
  app->Setup();
  NS_TEST_EXPECT_MSG_EQ(app->energySource == nullptr, true, "no energy source");
  NS_TEST_EXPECT_MSG_EQ(app->GetEnergyLevel(), 1.0, "full");
  app->m_low_power_threshold = 0.99;
  NS_TEST_EXPECT_MSG_EQ(app->IsLowBattery(), false, "never low");
  Simulator::Destroy();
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

PhoneChargesAtHome::PhoneChargesAtHome()
    : TestCase("a low phone walks home, charges there without moving, then moves on") {}

void PhoneChargesAtHome::DoRun() {
  DeviceProfilesConfig config;
  std::string error;
  NS_TEST_ASSERT_MSG_EQ(
      ParseDeviceProfiles(
          Config(
              "charging { go_home_soc { min: 0.5 max: 0.5 } stop_soc { min: 0.6 max: 0.6 } "
              "walk_speed_mps: 1 charge_current_a: 3 taper_start_soc: 0.55 check_interval_s: 1 }",
              "initial_charge { fraction_high: 0 high { min: 0.8 max: 1 } low { min: 0.45 max: "
              "0.45 } }"),
          config,
          error),
      true,
      error);

  NodeContainer nodes;
  NetDeviceContainer devices = OneWifiNode(nodes);
  Ptr<HomeChargingMobilityModel> m = CreateObject<HomeChargingMobilityModel>();
  m->SetInner(StraightWalk(2));
  nodes.Get(0)->AggregateObject(m);
  m->SetPosition(Vector(0, 0, 1.5));

  Stats stats;
  uint64_t trips = stats.getChargeTrips();
  double chargingTime = stats.getChargingTime();

  PhoneEnergyHelper phones(config);
  phones.Install(nodes, devices);
  Ptr<PhoneCharger> charger = phones.GetDevices()[0].charger;
  NS_TEST_ASSERT_MSG_EQ((charger != nullptr), true, "charging profile");

  struct Sample {
    PhoneCharger::State state;
    Vector position;
    Vector velocity;
    double soc;
  };
  std::vector<Sample> samples;
  auto sample = [&]() {
    samples.push_back(
        {charger->GetState(), m->GetPosition(), m->GetVelocity(), charger->GetStateOfCharge()});
  };
  // t = 1 s: below 50%, at x = 2 m, home in 2 s; 0.15 x 3.6 Ah at <= 3 A takes > 180 s
  for (double t : {0.5, 2.0, 50.0, 100.0, 150.0}) Simulator::Schedule(Seconds(t), sample);
  Simulator::Stop(Seconds(2000));
  Simulator::Run();
  sample();

  NS_TEST_ASSERT_MSG_EQ(samples.size(), 6u, "samples");
  NS_TEST_EXPECT_MSG_EQ((samples[0].state == PhoneCharger::State::IDLE), true, "not yet checked");
  NS_TEST_EXPECT_MSG_EQ(
      (samples[1].state == PhoneCharger::State::GOING_HOME),
      true,
      "walking home at t = 2");
  NS_TEST_EXPECT_MSG_EQ_TOL(samples[1].velocity.x, -1, 1e-9, "at the walking speed");
  for (size_t i = 2; i <= 4; i++) {
    NS_TEST_EXPECT_MSG_EQ((samples[i].state == PhoneCharger::State::CHARGING), true, "charging");
    NS_TEST_EXPECT_MSG_EQ(samples[i].position, Vector(0, 0, 1.5), "at home while charging");
    NS_TEST_EXPECT_MSG_EQ(samples[i].velocity, Vector(0, 0, 0), "not moving while charging");
  }
  NS_TEST_EXPECT_MSG_GT(samples[3].soc, samples[2].soc, "charge increases");
  NS_TEST_EXPECT_MSG_GT(samples[4].soc, samples[3].soc, "charge increases");
  NS_TEST_EXPECT_MSG_EQ((samples[5].state == PhoneCharger::State::IDLE), true, "done charging");
  NS_TEST_EXPECT_MSG_GT(samples[5].soc, 0.595, "charged to the stop level (minus the drain since)");
  NS_TEST_EXPECT_MSG_LT(samples[5].soc, 0.61, "without overshooting much");
  NS_TEST_EXPECT_MSG_EQ(
      (m->GetState() == HomeChargingMobilityModel::State::NORMAL),
      true,
      "normal mobility again");
  NS_TEST_EXPECT_MSG_GT(samples[5].position.x, 0, "moved on from home");
  NS_TEST_EXPECT_MSG_EQ_TOL(samples[5].velocity.x, 2, 1e-9, "at its normal velocity");
  NS_TEST_EXPECT_MSG_EQ(stats.getChargeTrips(), trips + 1, "one trip counted");
  NS_TEST_EXPECT_MSG_GT(stats.getChargingTime(), chargingTime + 100, "charging time counted");
  Simulator::Destroy();
}
