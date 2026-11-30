/// \file simulation-params.cc
/// \author Keefer Rourke <krourke@uoguelph.ca>
/// \author Marshall Asch <masch@uoguelph.ca>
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

#include <inttypes.h>
#include <cmath>
#include <fstream>
#include <regex>
#include <set>
#include <utility>

#include "ns3/command-line.h"
#include "ns3/double.h"
#include "ns3/nstime.h"
#include "ns3/random-variable-stream.h"
#include "ns3/random-walk-2d-mobility-model.h"

#include "simulation-params.h"

#include "../model/util.h"

namespace rhpman {
// static
std::pair<SimulationParameters, bool> SimulationParameters::parse(int argc, char* argv[]) {
  /* Default simulation values. */
  // Simulation run time.
  double optRuntime = 2.0_minutes;

  double optWaitTime = 30.0_seconds;

  // Node parameters.
  uint32_t optTotalNodes = 160;
  uint32_t optNodesPerPartition = 8;

  // Simulation area parameters.
  double optAreaWidth = 1000.0_meters;
  double optAreaLength = 1000.0_meters;

  // Shi and Chen describe a 4x4 grid of 16 partitions in the simulation,
  // but we allow this to be configurable.
  uint32_t optRows = 4;
  uint32_t optCols = 4;

  // Traveller mobility model parameters.
  double optTravellerVelocity = 20.0_mps;

  // Traveller random 2d walk mobility model parameters.
  // Note: Shi and Chen do not specify any parameters of their random walk
  //   mobility models.
  double optTravellerWalkDistance = 0.0_meters;
  double optTravellerWalkTime = 30.0_seconds;
  std::string optTravellerWalkMode = "distance";

  // Partition-bound node mobility model parameters.
  double optPbnVelocityMin = 1.0_mps;
  double optPbnVelocityMax = 10.0_mps;
  double optPbnVelocityChangeAfter = 100.0_seconds;

  // Link and network parameters.
  std::string optRoutingProtocol = "dsdv";
  double optWifiRadius = 100.0_meters;
  std::string optRadioModel = "disk";

  // Directional body shadowing for the realistic radio, 0 = off.
  double optBodyLoss = 0.0;

  // Energy model; "battery" is the original Li-ion cell on every node.
  std::string optEnergyModel = "battery";
#ifdef RHPMAN_DEFAULT_DEVICE_PROFILES
  std::string optDeviceProfiles = RHPMAN_DEFAULT_DEVICE_PROFILES;
#else
  std::string optDeviceProfiles = "";
#endif

  // Mobility model; "community" is the partitioned RHPMAN paper setup.
  std::string optMobilityModel = "community";
  std::string optMobilityTrace = "";

  // RHPMAN app parameters.
  double optCarryingThreshold = 0.6;
  double optForwardingThreshold = 0.4;
  uint8_t optNeighborhoodSize = 2;
  uint8_t optElectionNeighborhoodSize = 4;
  double optWcdc = 0.5;
  double optWcol = 0.5;
  double optProfileUpdateDelay = 6.0_seconds;

  // data access parameters
  double optPercentageDataOwners = 10;
  double optLookupTime = 30._seconds;
  double optUpdateTime = 120.0_seconds;
  uint32_t optDataSize = 512;

  uint32_t optStorageSpace = 160;
  uint32_t optBufferSpace = 10;

  double optElectionCooldown = 6.0_seconds;
  double optElectionPeriod = 6.0_seconds;
  double optPeerTimeout = 12.0_seconds;
  double optRequestTimeout = 0.0_seconds;  // set to 0 to ignore timeouts

  double optStorageWeight = 0.5;
  double optEnergyWeight = 0.5;
  double optProcessingWeight = 0.0;

  bool optStaggeredStart = false;
  bool optOptionCarrierForwarding = false;
  bool optOptionalCheckBuffer = false;
  bool optOptionalNoEmptyTransfers = false;

  double optLowPowerThreshold = 0.0;

  // Animation parameters.
  std::string animationTraceFilePath = "rhpman.xml";

  /* Setup commandline option for each simulation parameter. */
  CommandLine cmd;
  cmd.AddValue("runTime", "Simulation run time in seconds", optRuntime);
  cmd.AddValue("totalNodes", "Total number of nodes in the simulation", optTotalNodes);
  cmd.AddValue(
      "staggeredStart",
      "If the application starting should be staggered across the different nodes",
      optStaggeredStart);
  cmd.AddValue(
      "optionCarrierForwarding",
      "to enable the optional carrier forwarding",
      optOptionCarrierForwarding);
  cmd.AddValue(
      "optionalCheckBuffer",
      "to enable the optional checking the data items in the buffer when doing a lookup",
      optOptionalCheckBuffer);
  cmd.AddValue(
      "optionalNoEmptyTransfers",
      "to enable not sending unnecessary messages, ie. dont send transfer if there are no items",
      optOptionalNoEmptyTransfers);
  cmd.AddValue(
      "percentDataOwners",
      "Percent of nodes who have original data to deciminate",
      optPercentageDataOwners);
  cmd.AddValue(
      "lowPowerThreshold",
      "The battery precentage at which a node will step down as a replication node if it drops "
      "below this point",
      optLowPowerThreshold);
  cmd.AddValue(
      "lookupTime",
      "number of seconds to used to generate the delay between data lookup",
      optLookupTime);
  cmd.AddValue(
      "updateTime",
      "number of seconds to used to generate the delay between data updates",
      optUpdateTime);
  cmd.AddValue(
      "storageSpace",
      "The number of data items that can be stored in the devices storage space",
      optStorageSpace);
  cmd.AddValue(
      "bufferSpace",
      "The number of data items that can be stored in the devices FCFS buffer space",
      optBufferSpace);
  cmd.AddValue(
      "waitTime",
      "number of seconds to wait before starting the data access application",
      optWaitTime);
  cmd.AddValue("dataSize", "The number of bytes that make up a data object", optDataSize);
  cmd.AddValue("partitionNodes", "The number of nodes placed per partition", optNodesPerPartition);
  cmd.AddValue(
      "carryingThreshold",
      "The delivery probability threshold for a node to cache data",
      optCarryingThreshold);
  cmd.AddValue(
      "forwardingThreshold",
      "The delivery probability threshold for a node to forward data",
      optForwardingThreshold);
  cmd.AddValue(
      "hops",
      "The number of hops to consider in the neighborhood of a node",
      optNeighborhoodSize);
  cmd.AddValue(
      "replicationHops",
      "The number of hops to consider in the neighborhood of a node for replicating node elections",
      optElectionNeighborhoodSize);
  cmd.AddValue(
      "wcdc",
      "Weight of degree connectivity in delivery probability calculations (range [0, 1])",
      optWcdc);
  cmd.AddValue(
      "wcol",
      "Weight of colocation in delivery probability calculations (range [0, 1])",
      optWcol);
  cmd.AddValue(
      "profileUpdateDelay",
      "Number of seconds between profile updates",
      optProfileUpdateDelay);
  cmd.AddValue("areaWidth", "Width of the simulation area in meters", optAreaWidth);
  cmd.AddValue("areaLength", "Length of the simulation area in meters", optAreaLength);
  cmd.AddValue("gridRows", "Number of rows in the partition grid", optRows);
  cmd.AddValue("gridCols", "Number of columns in the partition grid", optCols);
  cmd.AddValue("travellerVelocity", "Velocity of traveller nodes in m/s", optTravellerVelocity);
  cmd.AddValue(
      "travellerWalkDist",
      "The distance in meters that traveller walks before changing "
      "directions",
      optTravellerWalkDistance);
  cmd.AddValue(
      "travellerWalkTime",
      "The time in seconds that should pass before a traveller changes "
      "directions",
      optTravellerWalkTime);
  cmd.AddValue(
      "travellerWalkMode",
      "Should a traveller change direction after distance walked or time "
      "passed; options are 'distance' or 'time' ",
      optTravellerWalkMode);
  cmd.AddValue(
      "pbnVelocityMin",
      "Minimum velocity of partition-bound-nodes in m/s",
      optPbnVelocityMin);
  cmd.AddValue(
      "pbnVelocityMax",
      "Maximum velocity of partition-bound-nodes in m/s",
      optPbnVelocityMax);
  cmd.AddValue(
      "pbnVelocityChangeAfter",
      "Number of seconds after which each partition-bound node should change velocity",
      optPbnVelocityChangeAfter);
  cmd.AddValue(
      "electionCooldown",
      "The number of seconds to wait before another election can be triggered",
      optElectionCooldown);
  cmd.AddValue(
      "electionPeriod",
      "The number of seconds to wait before checking the results of an election",
      optElectionPeriod);
  cmd.AddValue(
      "peerTimeout",
      "The number of seconds to wait before removing a node from the list of peers or removing it "
      "as a replication node",
      optPeerTimeout);
  cmd.AddValue(
      "requestTimeout",
      "The number of seconds to wait before marking a lookup as failed, (0 means that there is no "
      "timeout)",
      optRequestTimeout);
  cmd.AddValue(
      "storageWeight",
      "The available storage space weight used for the election fitness calculation (range [0, 1])",
      optStorageWeight);
  cmd.AddValue(
      "energyWeight",
      "The available energy level weight used for the election fitness calculation (range [0, 1])",
      optEnergyWeight);
  cmd.AddValue(
      "processingWeight",
      "The available processing power weight used for the election fitness calculation (CURRENTLY "
      "THIS MUST BE 0 )",
      optProcessingWeight);

  cmd.AddValue("routing", "One of either 'DSDV' or 'AODV'", optRoutingProtocol);
  cmd.AddValue("wifiRadius", "The radius of connectivity for each node in meters", optWifiRadius);
  cmd.AddValue(
      "radioModel",
      "Radio propagation model; 'disk' (ideal disk of wifiRadius), 'ns3' (ns-3 default "
      "LogDistance loss with the wifiRadius cutoff) or 'realistic' (802.11n 2.4 GHz, 3GPP UMi "
      "street canyon loss with shadowing, no cutoff; wifiRadius is ignored)",
      optRadioModel);
  cmd.AddValue(
      "mobilityModel",
      "Node mobility; 'community' (partition-bound random walk plus travellers, as in the paper), "
      "'trace' (ns-2 trace from mobilityTrace), 'gauss-markov' or 'steady-state-rwp' (whole "
      "area, speeds from pbnVelocityMin/pbnVelocityMax)",
      optMobilityModel);
  cmd.AddValue(
      "mobilityTrace",
      "Path to an ns-2 format mobility trace (used when mobilityModel is 'trace')",
      optMobilityTrace);
  cmd.AddValue(
      "bodyLoss",
      "Maximum loss in dB that the carrier's body adds at each end of a link when it is between "
      "the phone (in a pocket) and the other node; 0 disables it. Only for radioModel=realistic",
      optBodyLoss);
  cmd.AddValue(
      "energyModel",
      "Energy model; 'battery' (Li-ion cell on every node), 'none' (no energy model, the energy "
      "level is always 1) or 'phone' (smartphone fleet from deviceProfiles)",
      optEnergyModel);
  cmd.AddValue(
      "deviceProfiles",
      "Device profile file (protobuf text format) used by energyModel=phone",
      optDeviceProfiles);
  // cmd.AddValue("animationXml", "Output file path for NetAnim trace file",
  // animationTraceFilePath);
  cmd.Parse(argc, argv);

  /* Parse the parameters. */

  bool ok = true;
  SimulationParameters result;
  if (optCarryingThreshold < 0 || optCarryingThreshold > 1) {
    std::cerr << "Carrying threshold (" << optCarryingThreshold << ") is not a probability"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  if (optForwardingThreshold < 0 || optForwardingThreshold > 1) {
    std::cerr << "Forwarding threshold (" << optForwardingThreshold << ") is not a probability"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  if (optWcol < 0 || optWcol > 1) {
    std::cerr << "Colocation weight (" << optWcol << ") is not a probability" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  if (optWcdc < 0 || optWcdc > 1) {
    std::cerr << "Degree connectivity weight (" << optWcdc << ") is not a probability" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (!isEqual(optWcol + optWcdc, 1)) {
    std::cerr << "colocation and connectivity weights must sum to one" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (optLowPowerThreshold < 0 || optLowPowerThreshold > 1) {
    std::cerr << "Low power threshold (" << optLowPowerThreshold << ") is not a percentage"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (optStorageWeight < 0 || optStorageWeight > 1) {
    std::cerr << "Storage space weight (" << optStorageWeight << ") is not a probability"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  if (optEnergyWeight < 0 || optEnergyWeight > 1) {
    std::cerr << "Energy level weight (" << optEnergyWeight << ") is not a probability"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  if (optProcessingWeight != 0) {  // if (optProcessingWeight < 0 || optProcessingWeight > 1) {
    std::cerr << "Processing power weight (" << optProcessingWeight << ") is not a probability"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (!isEqual(optStorageWeight + optEnergyWeight + optProcessingWeight, 1)) {
    std::cerr << "Fitness weights must sum to one" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  RandomWalk2dMobilityModel::Mode travellerWalkMode;
  std::tie(travellerWalkMode, ok) = getWalkMode(optTravellerWalkMode);
  if (!ok) {
    std::cerr << "Unrecognized walk mode '" + optTravellerWalkMode + "'." << std::endl;
  }
  if (!optTravellerWalkDistance) {
    optTravellerWalkDistance = std::min(optAreaWidth, optAreaLength);
  }

  RoutingType routingType = getRoutingType(optRoutingProtocol);
  if (routingType == RoutingType::UNKNOWN) {
    std::cerr << "Unrecognized routing type '" + optRoutingProtocol + "'." << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (optRadioModel != "disk" && optRadioModel != "ns3" && optRadioModel != "realistic") {
    std::cerr << "Unrecognized radio model '" + optRadioModel + "'." << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (!(optBodyLoss >= 0) || !std::isfinite(optBodyLoss)) {
    std::cerr << "Body loss (" << optBodyLoss << " dB) must be >= 0" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  // the disk and ns3 radios are the paper's idealised channels, a body there makes no sense
  if (optBodyLoss > 0 && optRadioModel != "realistic") {
    std::cerr << "bodyLoss needs radioModel=realistic" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (optEnergyModel != "battery" && optEnergyModel != "none" && optEnergyModel != "phone") {
    std::cerr << "Unrecognized energy model '" + optEnergyModel + "'." << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }
  if (optEnergyModel == "phone") {
    std::string error;
    if (!LoadDeviceProfiles(optDeviceProfiles, result.deviceProfileConfig, error)) {
      std::cerr << "Invalid device profiles: " << error << std::endl;
      return std::pair<SimulationParameters, bool>(result, false);
    }
  }

  if (optMobilityModel != "community" && optMobilityModel != "trace" &&
      optMobilityModel != "gauss-markov" && optMobilityModel != "steady-state-rwp") {
    std::cerr << "Unrecognized mobility model '" + optMobilityModel + "'." << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (optMobilityModel == "trace") {
    std::string error;
    if (!validateNs2Trace(optMobilityTrace, optTotalNodes, error)) {
      std::cerr << "Invalid mobility trace: " << error << std::endl;
      return std::pair<SimulationParameters, bool>(result, false);
    }
  }

  if ((optMobilityModel == "gauss-markov" || optMobilityModel == "steady-state-rwp") &&
      (optPbnVelocityMin <= 0 || optPbnVelocityMin > optPbnVelocityMax)) {
    std::cerr << "The " << optMobilityModel
              << " mobility model needs 0 < pbnVelocityMin <= pbnVelocityMax" << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  // Partitions only exist for the community model; the other models ignore
  // the grid and move every node over the whole area.
  if (optMobilityModel == "community" && optNodesPerPartition * optCols * optRows > optTotalNodes) {
    std::cerr << "Too few nodes (" << optTotalNodes << ") to populate all " << optCols * optRows
              << " partitions with " << optNodesPerPartition << " nodes." << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  if (optPercentageDataOwners < 0.0 || optPercentageDataOwners > 100.0) {
    std::cerr << "percentage of data owners (" << optPercentageDataOwners << "%) is out of range"
              << std::endl;
    return std::pair<SimulationParameters, bool>(result, false);
  }

  Ptr<ConstantRandomVariable> travellerVelocityGenerator = CreateObject<ConstantRandomVariable>();
  travellerVelocityGenerator->SetAttribute("Constant", DoubleValue(optTravellerVelocity));

  Ptr<UniformRandomVariable> pbnVelocityGenerator = CreateObject<UniformRandomVariable>();
  pbnVelocityGenerator->SetAttribute("Min", DoubleValue(optPbnVelocityMin));
  pbnVelocityGenerator->SetAttribute("Max", DoubleValue(optPbnVelocityMax));

  result.runtime = Seconds(optRuntime);
  result.area = SimulationArea(
      std::pair<double, double>(0.0, 0.0),
      std::pair<double, double>(optAreaWidth, optAreaLength));
  result.rows = optRows;
  result.cols = optCols;

  result.totalNodes = optTotalNodes;
  result.dataOwners = std::round(optTotalNodes * (optPercentageDataOwners / 100.0));

  result.travellerNodes = optMobilityModel == "community"
                              ? optTotalNodes - (optNodesPerPartition * (optRows * optCols))
                              : 0;
  result.travellerVelocity = travellerVelocityGenerator;
  result.travellerDirectionChangePeriod = Seconds(optTravellerWalkTime);
  result.travellerDirectionChangeDistance = optTravellerWalkDistance;
  result.travellerWalkMode = travellerWalkMode;

  result.nodesPerPartition = optNodesPerPartition;
  result.pbnVelocity = pbnVelocityGenerator;
  result.pbnVelocityChangePeriod = Seconds(optPbnVelocityChangeAfter);

  result.routingProtocol = routingType;
  result.wifiRadius = optWifiRadius;
  result.radioModel = optRadioModel;
  result.mobilityModel = optMobilityModel;
  result.mobilityTrace = optMobilityTrace;
  result.bodyLoss = optBodyLoss;
  result.energyModel = optEnergyModel;
  result.deviceProfiles = optDeviceProfiles;
  // 3GPP TR 38.901 models need a real antenna height (UT 1.5 m); the paper
  // radios keep every node at z = 0 so their results are unchanged.
  result.nodeHeight = optRadioModel == "realistic" ? 1.5 : 0.0;
  result.carryingThreshold = optCarryingThreshold;
  result.forwardingThreshold = optForwardingThreshold;
  result.neighborhoodSize = optNeighborhoodSize;
  result.electionNeighborhoodSize = optElectionNeighborhoodSize;
  result.wcdc = optWcdc;
  result.wcol = optWcol;
  result.profileUpdateDelay = Seconds(optProfileUpdateDelay);

  result.lookupTime = Seconds(optLookupTime);
  result.updateTime = Seconds(optUpdateTime);
  result.dataSize = optDataSize;
  result.waitTime = Seconds(optWaitTime);

  result.electionCooldown = Seconds(optElectionCooldown);
  result.electionPeriod = Seconds(optElectionPeriod);
  result.peerTimeout = Seconds(optPeerTimeout);
  result.requestTimeout = Seconds(optRequestTimeout);

  result.storageWeight = optStorageWeight;
  result.energyWeight = optEnergyWeight;
  result.processingWeight = optProcessingWeight;

  result.storageSpace = optStorageSpace;
  result.bufferSpace = optBufferSpace;

  result.lowPowerThreshold = optLowPowerThreshold;

  result.staggeredStart = optStaggeredStart;
  result.optionCarrierForwarding = optOptionCarrierForwarding;
  result.optionalCheckBuffer = optOptionalCheckBuffer;
  result.optionalNoEmptyTransfers = optOptionalNoEmptyTransfers;

  result.netanimTraceFilePath = animationTraceFilePath;

  return std::pair<SimulationParameters, bool>(result, ok);
}

bool validateNs2Trace(const std::string& path, uint32_t totalNodes, std::string& error) {
  if (path.empty()) {
    error = "mobilityTrace must be set when mobilityModel is 'trace'";
    return false;
  }
  std::ifstream file(path);
  if (!file.is_open()) {
    error = "cannot open '" + path + "'";
    return false;
  }

  // Initial positions look like: $node_(12) set X_ 151.05
  // (timed "$ns_ at ..." lines do not count as initial positions).
  static const std::regex initial(R"(^\s*\$node_\((\d+)\)\s+set\s+([XY])_\s)");
  std::set<uint32_t> haveX;
  std::set<uint32_t> haveY;
  std::string line;
  std::smatch match;
  while (std::getline(file, line)) {
    if (std::regex_search(line, match, initial)) {
      uint64_t id = std::stoull(match[1].str());
      if (id >= totalNodes) continue;
      (match[2].str() == "X" ? haveX : haveY).insert(static_cast<uint32_t>(id));
    }
  }

  if (haveX.size() < totalNodes || haveY.size() < totalNodes) {
    error = "'" + path + "' sets an initial position for only " +
            std::to_string(std::min(haveX.size(), haveY.size())) + " of the " +
            std::to_string(totalNodes) + " nodes (ids 0.." + std::to_string(totalNodes - 1) +
            " need both X_ and Y_)";
    return false;
  }
  return true;
}
}  // namespace rhpman
