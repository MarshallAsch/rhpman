/// \file rhpman-example.cc
/// \author Keefer Rourke <krourke@uoguelph.ca>
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief Implementation and main function for a simulation that attempts to
///     reproduce the RHPMAN scheme and performance evaluation from Shi and Chen
///     2014.
///
/// Copyright (c) 2020 by Keefer Rourke <krourke@uoguelph.ca>
/// Copyright (c) 2021 by Marshall Asch <masch@uoguelph.ca>
/// Permission to use, copy, modify, and/or distribute this software for any
/// purpose with or without fee is hereby granted, provided that the above
/// copyright notice and this permission notice appear in all copies.
///
/// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH
/// REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY
/// AND FITNESS. IN NO EVENT SHALL ISC BE LIABLE FOR ANY SPECIAL, DIRECT,
/// INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM
/// LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE
/// OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
/// PERFORMANCE OF THIS SOFTWARE.

#include <sysexits.h>

#include "ns3/animation-interface.h"
#include "ns3/aodv-helper.h"
#include "ns3/box.h"
#include "ns3/channel-condition-model.h"
#include "ns3/command-line.h"
#include "ns3/config.h"
#include "ns3/core-module.h"
#include "ns3/double.h"
#include "ns3/dsdv-helper.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/ipv4-address-helper.h"
#include "ns3/ipv4-interface-container.h"
#include "ns3/ipv4-routing-helper.h"
#include "ns3/ipv6-address-helper.h"
#include "ns3/log.h"
#include "ns3/mobility-helper.h"
#include "ns3/mobility-model.h"
#include "ns3/multi-model-spectrum-channel.h"
#include "ns3/netanim-module.h"
#include "ns3/node-container.h"
#include "ns3/ns2-mobility-helper.h"
#include "ns3/nstime.h"
#include "ns3/object.h"
#include "ns3/pointer.h"
#include "ns3/propagation-delay-model.h"
#include "ns3/random-variable-stream.h"
#include "ns3/random-walk-2d-mobility-model.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/spectrum-wifi-helper.h"
#include "ns3/string.h"
#include "ns3/three-gpp-propagation-loss-model.h"
#include "ns3/wifi-phy.h"
#include "ns3/wifi-standards.h"
#include "ns3/yans-wifi-helper.h"

#include "ns3/energy-module.h"
#include "ns3/wifi-radio-energy-model-helper.h"

// #include "logging.h"
#include "ns3/body-shadowing-loss-model.h"
#include "ns3/data-access-helper.h"
#include "ns3/home-charging-mobility-model.h"
#include "ns3/phone-energy-helper.h"
#include "ns3/rhpman-helper.h"
#include "ns3/rhpman-stats.h"

#include "../model/nsutil.h"
#include "../model/util.h"
#include "simulation-area.h"
#include "simulation-params.h"

using namespace ns3;
using namespace rhpman;

NS_LOG_COMPONENT_DEFINE("RhpmanExample");

/// \brief Installs a mobility model of the given type on every node.
///     With wrapHome (--energyModel=phone) the model is wrapped in a
///     HomeChargingMobilityModel so the node can be sent home to charge; the
///     wrapper is what the node (and so the PHY) sees, the helper only sets the
///     initial position through it. Otherwise this is exactly
///     helper.SetMobilityModel + helper.Install.
template <typename... Ts>
void installMobility(
    MobilityHelper& helper,
    NodeContainer nodes,
    bool wrapHome,
    const std::string& type,
    Ts&&... args) {
  if (wrapHome) {
    ObjectFactory factory(type);
    factory.Set(args...);
    for (auto it = nodes.Begin(); it != nodes.End(); ++it) {
      Ptr<HomeChargingMobilityModel> wrapper = CreateObject<HomeChargingMobilityModel>();
      wrapper->SetInner(factory.Create<MobilityModel>());
      (*it)->AggregateObject(wrapper);
    }
  } else {
    helper.SetMobilityModel(type, std::forward<Ts>(args)...);
  }
  helper.Install(nodes);
}

/// \brief Whether node mobility is wrapped so nodes can go home to charge.
bool wrapHome(const SimulationParameters& params) {
  return params.energyModel == "phone" && params.mobilityModel != "trace";
}

/// \brief Creates and configures the traveller nodes according to simulation parameters.
///
/// \param params Simulation parameters.
/// \param nodes The container to add the new travellers to.
void setupTravellerNodes(const SimulationParameters& params, NodeContainer& nodes) {
  NS_LOG_UNCOND("Setting up traveller node mobility models...");
  NodeContainer travellers;
  travellers.Create(params.travellerNodes);

  MobilityHelper travellerMobilityHelper;

  travellerMobilityHelper.SetPositionAllocator(
      params.area.getRandomRectanglePositionAllocator(params.nodeHeight));
  installMobility(
      travellerMobilityHelper,
      travellers,
      wrapHome(params),
      "ns3::RandomWalk2dMobilityModel",
      "Bounds",
      RectangleValue(params.area.asRectangle()),
      "Speed",
      PointerValue(params.travellerVelocity),
      "Distance",
      DoubleValue(params.travellerDirectionChangeDistance),
      "Time",
      TimeValue(params.travellerDirectionChangePeriod),
      "Mode",
      EnumValue(params.travellerWalkMode));
  nodes.Add(travellers);
}

/// \brief Creates and configures the partition-bound nodes according to simulation parameters.
///
/// \param params Simulation parameters.
/// \param nodes The container to add the new pb nodes to.
void setupPbNodes(const SimulationParameters& params, NodeContainer& nodes) {
  NS_LOG_UNCOND("Setting up partition-bound node mobility models...");
  auto partitions = params.area.splitIntoGrid(params.rows, params.cols);
  std::vector<NodeContainer> pbnGroups(partitions.size());
  for (size_t i = 0; i < partitions.size(); i++) {
    auto partition = partitions[i];
    NS_LOG_DEBUG(
        "part [" << i << "] "
                 << "from (" << partition.minX() << "," << partition.minY() << ") to ("
                 << partition.maxX() << "," << partition.maxY() << ").");
    auto nodeContainer = pbnGroups[i];
    nodeContainer.Create(params.nodesPerPartition);
    MobilityHelper mobilityHelper;

    auto distance = std::min(partition.deltaX(), partition.deltaY());

    mobilityHelper.SetPositionAllocator(
        partition.getRandomRectanglePositionAllocator(params.nodeHeight));
    installMobility(
        mobilityHelper,
        nodeContainer,
        wrapHome(params),
        "ns3::RandomWalk2dMobilityModel",
        "Bounds",
        RectangleValue(partition.asRectangle()),
        "Speed",
        PointerValue(params.pbnVelocity),
        "Distance",
        DoubleValue(distance),
        "Time",
        TimeValue(params.pbnVelocityChangePeriod),
        "Mode",
        EnumValue(ns3::RandomWalk2dMobilityModel::Mode::MODE_TIME));

    nodes.Add(nodeContainer);
  }
}

/// \brief Creates all the nodes and gives them a mobility model that covers
///     the whole simulation area (every mobilityModel except "community").
///     There are no partitions or travellers in these models.
///
/// \param params Simulation parameters.
/// \param nodes The container to add the new nodes to.
void setupWholeAreaNodes(const SimulationParameters& params, NodeContainer& nodes) {
  NodeContainer created;
  created.Create(params.totalNodes);
  const double z = params.nodeHeight;

  if (params.mobilityModel == "trace") {
    NS_LOG_UNCOND("Loading ns-2 mobility trace " << params.mobilityTrace << "...");
    // Trace node id i drives the i-th node of the container.
    Ns2MobilityHelper ns2(params.mobilityTrace);
    ns2.Install(created.Begin(), created.End());
    // Traces are usually 2D (Z_ 0); raise the antennas to the radio's height.
    // setdest keeps the current z, so this holds for the whole run.
    if (z != 0.0) {
      for (auto it = created.Begin(); it != created.End(); ++it) {
        Ptr<MobilityModel> mobility = (*it)->GetObject<MobilityModel>();
        Vector pos = mobility->GetPosition();
        mobility->SetPosition(Vector(pos.x, pos.y, z));
      }
    }
  } else if (params.mobilityModel == "gauss-markov") {
    NS_LOG_UNCOND("Setting up Gauss-Markov node mobility models...");
    MobilityHelper mobilityHelper;
    mobilityHelper.SetPositionAllocator(params.area.getRandomRectanglePositionAllocator(z));
    // Mean speed per node ~ U(pbnVelocityMin, pbnVelocityMax) (1-10 m/s by default),
    // updated every second with memory alpha = 0.85. The pitch is fixed at 0
    // so the nodes stay at the antenna height.
    installMobility(
        mobilityHelper,
        created,
        wrapHome(params),
        "ns3::GaussMarkovMobilityModel",
        "Bounds",
        BoxValue(
            Box(params.area.minX(),
                params.area.maxX(),
                params.area.minY(),
                params.area.maxY(),
                z,
                z)),
        "TimeStep",
        TimeValue(Seconds(1)),
        "Alpha",
        DoubleValue(0.85),
        "MeanVelocity",
        PointerValue(params.pbnVelocity),
        "MeanDirection",
        StringValue("ns3::UniformRandomVariable[Min=0|Max=6.283185307]"),
        "MeanPitch",
        StringValue("ns3::ConstantRandomVariable[Constant=0.0]"),
        "NormalVelocity",
        StringValue("ns3::NormalRandomVariable[Mean=0.0|Variance=1.0|Bound=2.0]"),
        "NormalDirection",
        StringValue("ns3::NormalRandomVariable[Mean=0.0|Variance=0.2|Bound=0.4]"),
        "NormalPitch",
        StringValue("ns3::NormalRandomVariable[Mean=0.0|Variance=0.0|Bound=0.0]"));
  } else if (params.mobilityModel == "steady-state-rwp") {
    NS_LOG_UNCOND("Setting up steady-state random waypoint node mobility models...");
    // The model draws its own (steady-state) initial positions and speeds.
    MobilityHelper mobilityHelper;
    installMobility(
        mobilityHelper,
        created,
        wrapHome(params),
        "ns3::SteadyStateRandomWaypointMobilityModel",
        "MinSpeed",
        DoubleValue(params.pbnVelocity->GetMin()),
        "MaxSpeed",
        DoubleValue(params.pbnVelocity->GetMax()),
        "MinPause",
        DoubleValue(0.0),
        "MaxPause",
        DoubleValue(30.0),
        "MinX",
        DoubleValue(params.area.minX()),
        "MaxX",
        DoubleValue(params.area.maxX()),
        "MinY",
        DoubleValue(params.area.minY()),
        "MaxY",
        DoubleValue(params.area.maxY()),
        "Z",
        DoubleValue(z));
  } else {
    NS_FATAL_ERROR("Unknown mobility model " << params.mobilityModel);
  }

  nodes.Add(created);
}

/// \brief Installs the "realistic" radio: 802.11n (HT) on 2.4 GHz channel 6
///     with a SpectrumWifiPhy and a 3GPP TR 38.901 UMi street canyon
///     propagation loss (LOS/NLOS + log-normal shadowing), no range cutoff.
///
/// \param nodes The nodes to install the wifi devices on.
/// \param bodyLoss Maximum body shadowing loss per link end (dB), 0 for none.
/// \return The installed devices.
NetDeviceContainer setupRealisticWifi(NodeContainer& nodes, double bodyLoss) {
  const double frequency = 2.437e9;  // 2.4 GHz channel 6

  // LOS/NLOS state per link (TR 38.901 Table 7.4.2-1, UMi). Redrawn every
  // 10 s, roughly the time a pedestrian needs to cross the 50 m LOS
  // correlation distance of UMi (TR 38.901 Table 7.6.3.1-2); 0 would freeze
  // the state of each link for the whole simulation.
  Ptr<ThreeGppUmiStreetCanyonChannelConditionModel> condition =
      CreateObject<ThreeGppUmiStreetCanyonChannelConditionModel>();
  condition->SetAttribute("UpdatePeriod", TimeValue(Seconds(10)));

  Ptr<ThreeGppUmiStreetCanyonPropagationLossModel> loss =
      CreateObject<ThreeGppUmiStreetCanyonPropagationLossModel>();
  loss->SetAttribute("Frequency", DoubleValue(frequency));
  loss->SetAttribute("ShadowingEnabled", BooleanValue(true));
  loss->SetAttribute("ChannelConditionModel", PointerValue(condition));

  if (bodyLoss > 0) {
    // phone in a pocket: the carrier's body shadows the far side (see
    // BodyShadowingLossModel); orientations are drawn here in node order
    Ptr<BodyShadowingLossModel> body = CreateObject<BodyShadowingLossModel>();
    body->SetAttribute("MaxLoss", DoubleValue(bodyLoss));
    for (auto it = nodes.Begin(); it != nodes.End(); ++it) {
      body->DrawOrientation((*it)->GetObject<MobilityModel>());
    }
    loss->SetNext(body);
  }

  Ptr<MultiModelSpectrumChannel> channel = CreateObject<MultiModelSpectrumChannel>();
  channel->AddPropagationLossModel(loss);
  channel->SetPropagationDelayModel(CreateObject<ConstantSpeedPropagationDelayModel>());

  SpectrumWifiPhyHelper wifiPhy;
  wifiPhy.SetPcapDataLinkType(WifiPhyHelper::DLT_IEEE802_11_RADIO);
  wifiPhy.SetChannel(channel);
  wifiPhy.Set("ChannelSettings", StringValue("{6, 20, BAND_2_4GHZ, 0}"));
  // Typical smartphone 2.4 GHz output power (~63 mW), isotropic 0 dBi antenna.
  wifiPhy.Set("TxPowerStart", DoubleValue(18.0));
  wifiPhy.Set("TxPowerEnd", DoubleValue(18.0));
  // Work around an ns-3.49 bug: a signal below RxSensitivity that arrives
  // while a DSSS PHY header is being decoded resets the CCA state to IDLE and
  // the next preamble trips NS_ASSERT(!m_currentEvent) in PhyEntity. With a
  // sensitivity below any possible received power every signal takes the
  // normal preamble path instead; whether a frame is received is still decided
  // by the -82 dBm / 4 dB preamble detection threshold and the SINR, so
  // reception and interference are modelled the same way.
  wifiPhy.Set("RxSensitivity", DoubleValue(-200.0));

  WifiMacHelper wifiMac;
  wifiMac.SetType("ns3::AdhocWifiMac");

  WifiHelper wifi;
  wifi.SetStandard(WIFI_STANDARD_80211n);
  wifi.SetRemoteStationManager("ns3::MinstrelHtWifiManager");

  return wifi.Install(wifiPhy, wifiMac, nodes);
}

void resetStats(Stats stats) {
  stats.Print("Inital");
  stats.Reset();
}

int main(int argc, char* argv[]) {
  RngSeedManager::SetSeed(7);  // arbitrarily chosen
  Time::SetResolution(Time::NS);

  /* Setup and parse the command line options. */
  // Set up the command line options.
  SimulationParameters params;
  bool ok;
  std::tie(params, ok) = SimulationParameters::parse(argc, argv);

  if (!ok) {
    std::cerr << "Error parsing the parameters.\n";
    return -1;
  }

  /* Create nodes, network topology, and start simulation. */
  // RngSeedManager::SetSeed(params.seed);
  NodeContainer allAdHocNodes;
  NS_LOG_DEBUG("Simulation running over area: " << params.area);

  if (params.mobilityModel == "community") {
    // Set up the traveller nodes.
    // Travellers can move across the whole simulation space.
    setupTravellerNodes(params, allAdHocNodes);

    // Set up the partition-bound nodes.
    // Partition-bound nodes can only move within their grid.
    setupPbNodes(params, allAdHocNodes);
  } else {
    setupWholeAreaNodes(params, allAdHocNodes);
  }

  NS_LOG_UNCOND("Setting up wireless devices for all nodes...");
  NetDeviceContainer adhocDevices;
  if (params.radioModel == "realistic") {
    adhocDevices = setupRealisticWifi(allAdHocNodes, params.bodyLoss);
  } else {
    YansWifiPhyHelper wifiPhy;
    wifiPhy.SetPcapDataLinkType(YansWifiPhyHelper::DLT_IEEE802_11_RADIO);

    // radioModel "disk" (default) starts from an empty channel helper.
    // YansWifiChannelHelper::Default() (radioModel "ns3") also adds a
    // LogDistancePropagationLossModel. Chained with the range model below its ~107 dB loss at 100m
    // puts the signal under the -82 dBm preamble detection threshold the PHY uses since ns-3.33,
    // which shrinks the usable radio range to ~50m.
    YansWifiChannelHelper wifiChannel;
    if (params.radioModel == "ns3") {
      wifiChannel = YansWifiChannelHelper::Default();
    } else {
      wifiChannel.SetPropagationDelay("ns3::ConstantSpeedPropagationDelayModel");
    }

    // Shi and Chen refer to a 100m radius of connectivity for each node.
    // They do not assume any propagation loss model, so we use a constant
    // propagation loss model which amounts to having connectivity withing the
    // radius, and having no connectivity outside the radius.
    wifiChannel.AddPropagationLoss(
        "ns3::RangePropagationLossModel",
        "MaxRange",
        DoubleValue(params.wifiRadius));

    wifiPhy.SetChannel(wifiChannel.Create());

    WifiMacHelper wifiMac;
    wifiMac.SetType("ns3::AdhocWifiMac");

    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211b);

    NS_LOG_UNCOND("Assigning MAC addresses in ad-hoc mode...");
    adhocDevices = wifi.Install(wifiPhy, wifiMac, allAdHocNodes);
    // wifiPhy.EnablePcap("rhpman", adhocDevices);
  }

  /** Energy Model **/
  /***************************************************************************/
  /* energy source */
  if (params.energyModel == "battery") {
    NS_LOG_UNCOND("Assigning energy model...");

    // Li-ion battery (GenericBatteryModel, Panasonic CGR18650DA preset)
    energy::EnergySourceContainer sources = InstallLiIonEnergySource(allAdHocNodes);
    /* device energy model */
    WifiRadioEnergyModelHelper radioEnergyHelper;
    // configure radio energy model
    // install device model
    energy::DeviceEnergyModelContainer deviceModels =
        radioEnergyHelper.Install(adhocDevices, sources);
  } else if (params.energyModel == "phone") {
    NS_LOG_UNCOND("Assigning phone energy models from " << params.deviceProfiles << "...");
    PhoneEnergyHelper phones(params.deviceProfileConfig);
    phones.Install(allAdHocNodes, adhocDevices);
    Stats::EnableChargingStats(true);

    const auto& profiles = params.deviceProfileConfig.profiles;
    std::vector<uint32_t> perProfile(profiles.size(), 0);
    double minCharge = 1, maxCharge = 0, sumCharge = 0;
    bool anyCharging = false;
    for (const auto& device : phones.GetDevices()) {
      perProfile[device.profile]++;
      minCharge = std::min(minCharge, device.initialCharge);
      maxCharge = std::max(maxCharge, device.initialCharge);
      sumCharge += device.initialCharge;
      anyCharging = anyCharging || device.charger != nullptr;
    }
    for (size_t i = 0; i < profiles.size(); i++) {
      NS_LOG_UNCOND("  profile " << profiles[i].name << ": " << perProfile[i] << " devices");
    }
    NS_LOG_UNCOND(
        "  initial charge min " << minCharge << " mean " << sumCharge / phones.GetDevices().size()
                                << " max " << maxCharge);
    if (anyCharging && params.mobilityModel == "trace") {
      // a trace dictates every position, a node cannot leave it to walk home
      std::cerr << "warning: mobilityModel=trace cannot send nodes home, charging is disabled"
                << std::endl;
    }
  } else {
    NS_LOG_UNCOND("No energy model, every node always has full energy.");
  }
  /***************************************************************************/

  NS_LOG_UNCOND("Setting up Internet stacks...");
  InternetStackHelper internet;

  if (params.routingProtocol == RoutingType::DSDV) {
    NS_LOG_DEBUG("Using DSDV routing.");
    DsdvHelper dsdv;
    internet.SetRoutingHelper(dsdv);
  } else if (params.routingProtocol == RoutingType::AODV) {
    NS_LOG_DEBUG("Using AODV routing.");
    AodvHelper aodv;
    internet.SetRoutingHelper(aodv);
  }
  internet.Install(allAdHocNodes);
  Ipv4AddressHelper adhocAddresses;
  adhocAddresses.SetBase("10.1.0.0", "255.255.0.0");
  adhocAddresses.Assign(adhocDevices);

  // Install the RHPMAN Scheme onto each node.
  RhpmanAppHelper rhpman;
  rhpman.SetAttribute("CarryingThreshold", DoubleValue(params.carryingThreshold));
  rhpman.SetAttribute("ForwardingThreshold", DoubleValue(params.forwardingThreshold));
  rhpman.SetAttribute("NeighborhoodSize", UintegerValue(params.neighborhoodSize));
  rhpman.SetAttribute("StorageSpace", UintegerValue(params.storageSpace));
  rhpman.SetAttribute("BufferSpace", UintegerValue(params.bufferSpace));
  rhpman.SetAttribute("ElectionNeighborhoodSize", UintegerValue(params.electionNeighborhoodSize));
  rhpman.SetAttribute("ColocationWeight", DoubleValue(params.wcol));
  rhpman.SetAttribute("DegreeConnectivityWeight", DoubleValue(params.wcdc));
  rhpman.SetAttribute("ProfileUpdateDelay", TimeValue(params.profileUpdateDelay));
  rhpman.SetAttribute("ElectionCooldown", TimeValue(params.electionCooldown));
  rhpman.SetAttribute("ElectionPeriod", TimeValue(params.electionPeriod));
  rhpman.SetAttribute("PeerTimeout", TimeValue(params.peerTimeout));
  rhpman.SetAttribute("RequestTimeout", TimeValue(params.requestTimeout));
  rhpman.SetAttribute("StorageWeight", DoubleValue(params.storageWeight));
  rhpman.SetAttribute("EnergyWeight", DoubleValue(params.energyWeight));
  rhpman.SetAttribute("ProcessingWeight", DoubleValue(params.processingWeight));
  rhpman.SetAttribute("LowPowerThreshold", DoubleValue(params.lowPowerThreshold));
  rhpman.SetAttribute("OptionCarrierForwarding", BooleanValue(params.optionCarrierForwarding));
  rhpman.SetAttribute("OptionalCheckBuffer", BooleanValue(params.optionalCheckBuffer));
  rhpman.SetAttribute("OptionalNoEmptyTransfers", BooleanValue(params.optionalNoEmptyTransfers));

  ApplicationContainer rhpmanApps = rhpman.Install(allAdHocNodes);

  Ptr<UniformRandomVariable> jitter = CreateObject<UniformRandomVariable>();
  jitter->SetAttribute("Min", DoubleValue(0));
  jitter->SetAttribute("Max", DoubleValue(1.0));

  if (params.staggeredStart) {
    rhpmanApps.StartWithJitter(Seconds(0), jitter);
  } else {
    rhpmanApps.Start(Seconds(0));
  }
  rhpmanApps.Stop(params.runtime);

  // Install the RHPMAN Scheme onto each node.
  DataAccessHelper dataAccess;
  dataAccess.SetAttribute("RequestTime", TimeValue(params.lookupTime));
  dataAccess.SetAttribute("UpdateTime", TimeValue(params.updateTime));
  dataAccess.SetAttribute("DataSize", UintegerValue(params.dataSize));

  dataAccess.SetDataOwners(params.dataOwners);
  ApplicationContainer accessApps = dataAccess.Install(allAdHocNodes);

  if (params.staggeredStart) {
    accessApps.StartWithJitter(params.waitTime, jitter);
  } else {
    accessApps.Start(params.waitTime);
  }
  accessApps.Stop(params.runtime);

  // this will reset the statistics before the data access application begins

  Stats stats;
  Simulator::Schedule(params.waitTime, &resetStats, stats);

  // Run the simulation with support for animations.
  // AnimationInterface anim(params.netanimTraceFilePath);
  NS_LOG_UNCOND("Running simulation for " << params.runtime.GetSeconds() << " seconds...");
  Simulator::Stop(params.runtime + 1.0_sec);
  // Simulator::Stop();
  Simulator::Run();
  Simulator::Destroy();
  NS_LOG_UNCOND("Done.");

  stats.Print("Final");

  RhpmanApp::CleanUp();

  return EX_OK;
}
