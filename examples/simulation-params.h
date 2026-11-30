/// \file simulation-params.h
/// \author Keefer Rourke <mail@krourke.org>
/// \brief All simulation parameters are declared in this file.
///
/// Copyright (c) 2020 by Keefer Rourke <krourke@uoguelph.ca>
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

#ifndef __RHPMAN_SIMULATION_PARAMS_H
#define __RHPMAN_SIMULATION_PARAMS_H

#include <inttypes.h>
#include <string>
#include <utility>

#include "ns3/nstime.h"
#include "ns3/random-variable-stream.h"
#include "ns3/random-walk-2d-mobility-model.h"

#include "ns3/device-profiles.h"

#include "../model/nsutil.h"
#include "../model/util.h"
#include "simulation-area.h"

namespace rhpman {

// TODO: Add parameters for neighborhood sizes, tau and sigma.

/// \brief Encapsulates parsing parameters from the CommandLine.
///     Each public member of this class corresponds to a strongly typed object
///     built from one or more of the commandline arguments.
///     Default parameter values are defined in the SimulationParameters::parse
///     method.
/// \see SimulationParameters::parse
class SimulationParameters {
 public:
  /// Simulation runtime.
  ns3::Time runtime;
  /// Total nodes used in the simulation.
  uint32_t totalNodes;
  /// Number of nodes per partition.
  uint32_t nodesPerPartition;
  /// Number of traveller nodes (computed).
  uint32_t travellerNodes;
  /// Number of nodes who own data at the start of the simulation (computed).
  uint32_t dataOwners;
  /// RHPMAN carrying threshold (tau).
  double carryingThreshold;
  /// RHPMAN forwarding threshold (sigma).
  double forwardingThreshold;
  /// Weight of degree connectivity in delivery calculations.
  double wcdc;
  /// Weight of colocation in delivery calculations.
  double wcol;
  /// Time between profile updates.
  ns3::Time profileUpdateDelay;
  /// The number of hops defining the neighborhood of the node.
  uint8_t neighborhoodSize;
  /// The number of hops defining the neighborhood considered for a replicating
  /// node election.
  uint8_t electionNeighborhoodSize;
  /// The simulation area.
  SimulationArea area;
  /// The number of horizontal partitions.
  uint32_t rows;
  /// The number of vertical partitions.
  uint32_t cols;
  /// The velocity of the travellers.
  ns3::Ptr<ns3::ConstantRandomVariable> travellerVelocity;
  /// The period after which traveller nodes should change their direction if
  /// the travellerWalkMode is MODE_TIME.
  ns3::Time travellerDirectionChangePeriod;

  ns3::Time updateTime;
  ns3::Time lookupTime;
  ns3::Time waitTime;
  uint32_t dataSize;

  ns3::Time electionCooldown;
  ns3::Time electionPeriod;
  ns3::Time peerTimeout;
  ns3::Time requestTimeout;

  double storageWeight;
  double energyWeight;
  double processingWeight;

  bool staggeredStart;
  bool optionCarrierForwarding;
  bool optionalCheckBuffer;
  bool optionalNoEmptyTransfers;

  double lowPowerThreshold;

  uint32_t storageSpace;
  uint32_t bufferSpace;

  /// The distance after which traveller nodes should change their direction if
  /// the travellerWalkMode is MODE_DISTANCE.
  double travellerDirectionChangeDistance;
  /// Governs the behaviour of the traveller nodes' walking.
  ns3::RandomWalk2dMobilityModel::Mode travellerWalkMode;
  /// The velocity of the partition-bound nodes.
  ns3::Ptr<ns3::UniformRandomVariable> pbnVelocity;
  /// The period after which partition-bound nodes change velocity.
  ns3::Time pbnVelocityChangePeriod;
  /// Indicates the type of routing to use for the simulation.
  rhpman::RoutingType routingProtocol;
  /// The radius of connectivity for each node.
  double wifiRadius;
  /// The radio propagation model: "disk" (ideal range-only disk of
  /// wifiRadius), "ns3" (ns-3 default LogDistance loss plus the range cutoff)
  /// or "realistic" (802.11n 2.4 GHz SpectrumWifiPhy with 3GPP UMi street
  /// canyon loss and shadowing, no range cutoff).
  std::string radioModel;
  /// The mobility model: "community" (partition-bound random walk plus
  /// travellers, the RHPMAN paper setup), "trace" (ns-2 trace file),
  /// "gauss-markov" or "steady-state-rwp" (both over the whole area).
  std::string mobilityModel;
  /// Path to the ns-2 mobility trace used when mobilityModel is "trace".
  std::string mobilityTrace;
  /// Antenna height (z coordinate) of every node in meters. 0 for the "disk"
  /// and "ns3" radios (unchanged paper setup), 1.5 m (handset) for "realistic".
  double nodeHeight;
  /// Maximum body shadowing loss (dB) of one end of a link for the realistic
  /// radio, 0 disables the BodyShadowingLossModel.
  double bodyLoss;
  /// "battery" (Li-ion cell on every node, the default), "none" (no energy
  /// model, energy level always 1) or "phone" (smartphone fleet from
  /// deviceProfiles).
  std::string energyModel;
  /// Path to the device profile file used by the phone energy model.
  std::string deviceProfiles;
  /// The parsed device profiles (only for energyModel "phone").
  DeviceProfilesConfig deviceProfileConfig;
  /// The path on disk to output the NetAnim trace XML file for visualizing the
  /// results of the simulation.
  std::string netanimTraceFilePath;

  SimulationParameters() {}

  /// \brief Parses command line options to set simulation parameters.
  ///
  /// \param argc The number of command line options passed to the program.
  /// \param argv The raw program arguments.
  /// \return std::pair<SimulationParameters, bool>
  ///   If the boolean value is false, there was an error calling the program,
  ///   and so the construction of the simulation parameters does not make sense.
  ///   If it is true, construction succeeded and the simulation may run.
  ///
  static std::pair<SimulationParameters, bool> parse(int argc, char* argv[]);
};

/// \brief Checks that an ns-2 mobility trace sets an initial X_ and Y_
///     position for every node id in [0, totalNodes).
///
/// \param path Path to the ns-2 trace file.
/// \param totalNodes The number of nodes that must be present in the trace.
/// \param error Set to a description of the problem when false is returned.
/// \return true if the file could be read and contains all the nodes.
bool validateNs2Trace(const std::string& path, uint32_t totalNodes, std::string& error);

}  // namespace rhpman

#endif
