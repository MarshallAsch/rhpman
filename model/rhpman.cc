/// \file rhpman.cc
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

#include <algorithm>
#include <map>

#include <cfloat>
#include <limits>

#include "ns3/application-container.h"
#include "ns3/application.h"
#include "ns3/applications-module.h"
#include "ns3/attribute.h"
//#include "ns3/core-module.h"
#include "ns3/double.h"
#include "ns3/enum.h"
#include "ns3/node-container.h"
#include "ns3/object-base.h"
#include "ns3/object-factory.h"
#include "ns3/output-stream-wrapper.h"
#include "ns3/pointer.h"
#include "ns3/udp-socket-factory.h"

#include "ns3/generic-battery-model.h"
#include "ns3/wifi-radio-energy-model.h"

#include "logging.h"
#include "nsutil.h"
#include "rhpman.h"
#include "util.h"

#include "proto/messages.pb.h"

namespace rhpman {

using namespace ns3;

static Ptr<Packet> GeneratePacket(const rhpman::packets::Message message);
static rhpman::packets::Message ParsePacket(const Ptr<Packet> packet);
static void FillDataItem(rhpman::packets::DataItem* item, const std::shared_ptr<DataItem> data);
static std::shared_ptr<DataItem> ToDataItem(const rhpman::packets::DataItem& item);

NS_OBJECT_ENSURE_REGISTERED(RhpmanApp);

// static
TypeId RhpmanApp::GetTypeId() {
  static TypeId id =
      TypeId("rhpman::RhpmanApp")
          .SetParent<Application>()
          .SetGroupName("Applications")
          .AddConstructor<RhpmanApp>()
          .AddAttribute(
              "ForwardingThreshold",
              "If probability of delivery to a node is higher than this value, data is forwarded "
              "(sigma)",
              DoubleValue(0.4),
              MakeDoubleAccessor(&RhpmanApp::m_forwardingThreshold),
              MakeDoubleChecker<double>(0.0, 1.0))
          .AddAttribute(
              "CarryingThreshold",
              "If probability of delivery to a node is hight than this value, data is cached (tau)",
              DoubleValue(0.6),
              MakeDoubleAccessor(&RhpmanApp::m_carryingThreshold),
              MakeDoubleChecker<double>(0.0, 1.0))
          .AddAttribute(
              "StorageWeight",
              "The weight of the storage component of the election fitness calculation"
              "(w_s)",
              DoubleValue(1),
              MakeDoubleAccessor(&RhpmanApp::m_ws),
              MakeDoubleChecker<double>(0.0, 1.0))
          .AddAttribute(
              "LowPowerThreshold",
              "The battery precentage at which a node will step down as a replication node if it "
              "drops below this point",
              DoubleValue(0.0),
              MakeDoubleAccessor(&RhpmanApp::m_low_power_threshold),
              MakeDoubleChecker<double>(0.0, 1.0))
          .AddAttribute(
              "EnergyWeight",
              "The weight of the energy component of the election fitness calculation"
              "(w_e)",
              DoubleValue(0),
              MakeDoubleAccessor(&RhpmanApp::m_we),
              MakeDoubleChecker<double>(0.0, 1.0))
          .AddAttribute(
              "ProcessingWeight",
              "The weight of the processing component of the election fitness calculation"
              "(w_p)",
              DoubleValue(0),
              MakeDoubleAccessor(&RhpmanApp::m_wp),
              MakeDoubleChecker<double>(0.0, 1.0))
          .AddAttribute(
              "DegreeConnectivityWeight",
              "Weight of degree connectivity for computing delivery probabilities (w_cdc)",
              DoubleValue(0.5),
              MakeDoubleAccessor(&RhpmanApp::m_wcdc),
              MakeDoubleChecker<double>(0.0))
          .AddAttribute(
              "ColocationWeight",
              "Weight of colocation for computing delivery probabilities (w_col)",
              DoubleValue(0.5),
              MakeDoubleAccessor(&RhpmanApp::m_wcol),
              MakeDoubleChecker<double>(0.0))
          .AddAttribute(
              "NeighborhoodSize",
              "Number of hops considered to be in the neighborhood of this node (h)",
              UintegerValue(2),
              MakeUintegerAccessor(&RhpmanApp::m_neighborhoodHops),
              MakeUintegerChecker<uint32_t>(1))
          .AddAttribute(
              "ElectionNeighborhoodSize",
              "Number of hops considered to be in the election neighborhood of this node (h_r)",
              UintegerValue(4),
              MakeUintegerAccessor(&RhpmanApp::m_electionNeighborhoodHops),
              MakeUintegerChecker<uint32_t>(1))
          .AddAttribute(
              "StorageSpace",
              "Number of data items that a node can hold",
              UintegerValue(10),
              MakeUintegerAccessor(&RhpmanApp::m_storageSpace),
              MakeUintegerChecker<uint32_t>(1))
          .AddAttribute(
              "BufferSpace",
              "Number of data items that a node can hold",
              UintegerValue(10),
              MakeUintegerAccessor(&RhpmanApp::m_bufferSpace),
              MakeUintegerChecker<uint32_t>(1))
          .AddAttribute(
              "ProfileUpdateDelay",
              "Time to wait between profile update and exchange (T)",
              TimeValue(6.0_sec),
              MakeTimeAccessor(&RhpmanApp::m_profileDelay),
              MakeTimeChecker(0.1_sec))
          .AddAttribute(
              "RequestTimeout",
              "Time to wait after a lookup is made before it is marked as unsuccessful (T)",
              TimeValue(0.0_sec),
              MakeTimeAccessor(&RhpmanApp::m_request_timeout),
              MakeTimeChecker(0.0_sec))
          .AddAttribute(
              "PeerTimeout",
              "Time to wait between last hearing from a node and removing them from the list of "
              "neighbors or replicating nodes (T)",
              TimeValue(12.0_sec),
              MakeTimeAccessor(&RhpmanApp::m_peer_timeout),
              MakeTimeChecker(0.1_sec))
          .AddAttribute(
              "ElectionPeriod",
              "Time to wait between before checking the results of an election (Ta)",
              TimeValue(6.0_sec),
              MakeTimeAccessor(&RhpmanApp::m_election_period),
              MakeTimeChecker(0.1_sec))
          .AddAttribute(
              "ElectionCooldown",
              "Time to wait before an election can be started again (T)",
              TimeValue(6.0_sec),
              MakeTimeAccessor(&RhpmanApp::m_election_cooldown),
              MakeTimeChecker(0.1_sec))
          .AddAttribute(
              "lookup_success_cb",
              "a callback to be called when a data item is successfully found",
              CallbackValue(),
              MakeCallbackAccessor(&RhpmanApp::m_success),
              MakeCallbackChecker())
          .AddAttribute(
              "lookup_failed_cb",
              "a callback to be called when a data lookup times out",
              CallbackValue(),
              MakeCallbackAccessor(&RhpmanApp::m_failed),
              MakeCallbackChecker())
          .AddAttribute(
              "OptionCarrierForwarding",
              "",
              BooleanValue(false),
              MakeBooleanAccessor(&RhpmanApp::m_optionCarrierForwarding),
              MakeBooleanChecker())
          .AddAttribute(
              "OptionalCheckBuffer",
              "",
              BooleanValue(false),
              MakeBooleanAccessor(&RhpmanApp::m_optionalCheckBuffer),
              MakeBooleanChecker())
          .AddAttribute(
              "OptionalNoEmptyTransfers",
              "",
              BooleanValue(false),
              MakeBooleanAccessor(&RhpmanApp::m_optionalNoEmptyTransfers),
              MakeBooleanChecker())
          .AddAttribute(
              "OutOfOrderBufferSize",
              "Number of out of sequence updates of a data item a replica holder keeps while it "
              "waits for the missing versions, when full the gap is skipped",
              UintegerValue(5),
              MakeUintegerAccessor(&RhpmanApp::m_outOfOrderBufferSize),
              MakeUintegerChecker<uint32_t>(1))
          .AddAttribute(
              "OutOfOrderTimeout",
              "Time a replica holder waits for missing versions before it applies the out of "
              "sequence updates anyway (0 waits forever)",
              TimeValue(60.0_sec),
              MakeTimeAccessor(&RhpmanApp::m_outOfOrderTimeout),
              MakeTimeChecker(0.0_sec));
  return id;
}

// override
void RhpmanApp::StartApplication() {
  if (m_state == State::RUNNING) {
    NS_LOG_DEBUG("Ignoring RhpmanApp::StartApplication request on already started application");
    return;
  }
  NS_LOG_DEBUG("Starting RhpmanApp at: "<< Simulator::Now().GetMilliSeconds() << "ms");
  m_state = State::NOT_STARTED;

  Setup();
  // set powerloss callbacks (a node without an energy source, --energyModel=none, never runs out)
  if (energySource != nullptr) {
    energy::DeviceEnergyModelContainer models =
        energySource->FindDeviceEnergyModels("ns3::WifiRadioEnergyModel");
    if (models.GetN() > 0) {
      Ptr<WifiRadioEnergyModel> model = models.Get(0)->GetObject<WifiRadioEnergyModel>();
      model->SetEnergyDepletionCallback(MakeCallback(&RhpmanApp::PowerLossHandler, this));
      model->SetEnergyRechargedCallback(MakeCallback(&RhpmanApp::PowerRechargedHandler, this));
    }
  }

  if (m_socket_recv == nullptr) {
    m_socket_recv = SetupSocket(APPLICATION_PORT, 0);
  }

  if (m_neighborhood_socket == nullptr) {
    m_neighborhood_socket = SetupSocket(APPLICATION_PORT, m_neighborhoodHops);
  }

  if (m_election_socket == nullptr) {
    m_election_socket = SetupSocket(APPLICATION_PORT, m_electionNeighborhoodHops);
  }

  // keep any items that were saved before this app started (e.g. the DataAccess app on a data
  // owner started first), Init would otherwise wipe them
  std::vector<std::shared_ptr<DataItem>> savedItems = m_storage.GetAll();
  m_storage.Init(m_storageSpace);
  for (auto& item : savedItems) {
    m_storage.StoreItem(item);
  }
  m_buffer.Init(m_bufferSpace);

  SetupPeerTable();

  m_forwardJitter = CreateObject<UniformRandomVariable>();
  m_forwardJitter->SetAttribute("Min", DoubleValue(0.0));
  m_forwardJitter->SetAttribute("Max", DoubleValue(0.01));

  m_min_ping_time = Simulator::Now();
  m_state = State::RUNNING;

  // start inital replica node election, its ping also counts as the first periodic ping
  RunElection();

  // TODO: Schedule events.
  SchedulePing();
  ScheduleElectionWatchdog();
  ScheduleRefreshRoutingTable();
}

// override
void RhpmanApp::StopApplication() {
  if (m_state == State::NOT_STARTED) {
    NS_LOG_ERROR("Called RhpmanApp::StopApplication on a NOT_STARTED instance");
    return;
  }
  if (m_state == State::STOPPED) {
    NS_LOG_DEBUG("Ignoring RhpmanApp::StopApplication on already stopped instance");
    return;
  }

  if (m_socket_recv != nullptr) {
    DestroySocket(m_socket_recv);
    m_socket_recv = nullptr;
  }

  if (m_neighborhood_socket != nullptr) {
    DestroySocket(m_neighborhood_socket);
    m_neighborhood_socket = nullptr;
  }

  if (m_election_socket != nullptr) {
    DestroySocket(m_election_socket);
    m_election_socket = nullptr;
  }

  m_state = State::STOPPED;

  std::cerr << "Node: " << GetNode()->GetId() << " has " << GetEnergyLevel() << " battery left\n";

  // TODO: Cancel events.
  // std::cout << "stopping \n";
  stats.addPending(m_pendingLookups.size());
  m_election_watchdog_event.Cancel();
  m_replica_exit_event.Cancel();
  m_ping_event.Cancel();
  m_election_results_event.Cancel();
  m_table_update_event.Cancel();
  CancelEventMap(m_profileTimeouts);
  CancelEventMap(m_lookupTimeouts);
}

// ================================================
//  Public interface to the storage application
// ================================================

// this is public and is how any data lookup is made
void RhpmanApp::Lookup(uint64_t id) {
  stats.incLookup();
  // check cache
  std::shared_ptr<DataItem> item = CheckLocalStorage(id);
  if (item != NULL) {
    stats.incCache();
    return SuccessfulLookup(item);
  }

  // run semi probabilistic lookup
  uint64_t requestID = GenerateMessageID();
  m_queryTimes[requestID] = Simulator::Now();
  FlagIgnoreMessage(requestID);
  RunProbabilisticLookup(requestID, id, m_address, CalculateProfile());

  ScheduleLookupTimeout(requestID, id);
}

// this is public and is how new data items are stored in the network
// if there is no more space in the local cache false is returned, otherwise it is true
bool RhpmanApp::Save(std::shared_ptr<DataItem> data) {
  stats.incSave();

  if (m_state != State::RUNNING) {
    // the app has not started yet (or was stopped) so there is no socket to disseminate the item
    // with, just keep it locally. StartApplication preserves items saved before it runs.
    if (m_state == State::NOT_STARTED && m_storage.Count() == 0 && m_storage.GetFreeSpace() == 0) {
      m_storage.Init(m_storageSpace);
    }
    return m_storage.StoreItem(data);
  }

  bool status = m_storage.StoreItem(data);

  Ptr<Packet> message = GenerateStore(data);
  SemiProbabilisticSend(message, 0, m_forwardingThreshold, Stats::Type::STORE);

  return status;
}

// this is public and is how the owner of a data item publishes a new version of it (paper 4.4), the
// update is disseminated the same way as the original item
bool RhpmanApp::Update(std::shared_ptr<DataItem> data) {
  stats.incUpdate();

  bool status = m_storage.ReplaceItem(data);
  if (m_state != State::RUNNING) return status;

  Ptr<Packet> message = GenerateStore(data);
  SemiProbabilisticSend(message, 0, m_forwardingThreshold, Stats::Type::STORE);

  return status;
}

// this is a helper and will return the number of data items that can be stored in local storage
uint32_t RhpmanApp::GetFreeSpace() const { return m_storage.GetFreeSpace(); }

RhpmanApp::Role RhpmanApp::GetRole() const { return m_role; }

RhpmanApp::State RhpmanApp::GetState() const { return m_state; }

void RhpmanApp::RegisterSuccessCallback(Callback<void, std::shared_ptr<DataItem>> success) {
  m_success = success;
}

void RhpmanApp::RegisterFailureCallback(Callback<void, uint64_t> fail) { m_failed = fail; }

void RhpmanApp::ClearBuffer() {
  m_buffer.ClearStorage();
  m_bufferDelivered.clear();
}

void RhpmanApp::ClearStorage() {
  m_storage.ClearStorage();
  m_outOfOrder.clear();
}

// ================================================
//  setup helpers
// ================================================

// this will get the nodes IPv4 address and return it as a 32 bit integer
uint32_t RhpmanApp::GetID() {
  Ptr<Ipv4> ipv4 = GetNode()->GetObject<Ipv4>();
  Ipv4InterfaceAddress iaddr = ipv4->GetAddress(1, 0);
  Ipv4Address ipAddr = iaddr.GetLocal();

  uint32_t addr = ipAddr.Get();

  // This next line will print the ipv4 address in a.b.c.d format
  // std::cout << "addr: " << ((addr >> 24) & 0x00ff) << "." << ((addr >> 16) & 0x00ff) << "." <<
  // ((addr >> 8) & 0x00ff) << "." << ((addr) & 0x00ff) << "\n";

  return addr;
}

Ptr<Socket> RhpmanApp::SetupRcvSocket(uint16_t port) {
  Ptr<Socket> socket;
  socket = Socket::CreateSocket(GetNode(), UdpSocketFactory::GetTypeId());

  InetSocketAddress local = InetSocketAddress(Ipv4Address::GetAny(), port);
  if (socket->Bind(local) == -1) {
    NS_FATAL_ERROR("Failed to bind socket");
  }

  socket->SetRecvCallback(MakeCallback(&RhpmanApp::HandleRequest, this));
  return socket;
}

Ptr<Socket> RhpmanApp::SetupSendSocket(uint16_t port, uint8_t ttl) {
  Ptr<Socket> socket;
  socket = Socket::CreateSocket(GetNode(), UdpSocketFactory::GetTypeId());

  socket->Connect(InetSocketAddress(Ipv4Address::GetBroadcast(), port));
  socket->SetAllowBroadcast(true);
  socket->SetIpTtl(ttl);

  socket->SetRecvCallback(MakeCallback(&RhpmanApp::HandleRequest, this));
  return socket;
}

Ptr<Socket> RhpmanApp::SetupSocket(uint16_t port, uint32_t ttl) {
  return ttl == 0 ? SetupRcvSocket(port) : SetupSendSocket(port, ttl);
}

// The routing table is sampled every m_table_refresh_interval (at most 1s), and the change degree
// compares the newest sample against the one taken T (m_profileDelay) seconds earlier, so keep
// intervals + 1 samples.
void RhpmanApp::SetupPeerTable() {
  uint32_t intervals = std::max<uint32_t>(1, std::ceil(m_profileDelay.GetSeconds()));
  m_table_refresh_interval = Seconds(m_profileDelay.GetSeconds() / intervals);
  m_peerTable = Table(intervals + 1, m_neighborhoodHops);
  m_zone.clear();
}

void RhpmanApp::DestroySocket(Ptr<Socket> socket) {
  socket->Close();
  socket->SetRecvCallback(MakeNullCallback<void, Ptr<Socket>>());
}

// ================================================
//  send wrappers
// ================================================

void RhpmanApp::SemiProbabilisticSend(
    Ptr<Packet> message,
    uint32_t srcAddr,
    double sigma,
    Stats::Type type) {
  // deterministic part: every replica holder in the disseminating zone (h hops)
  std::set<uint32_t> replicas = GetReplicaHoldersInZone();
  SendToNodes(message, replicas, type);

  // probabilistic part: nodes in the disseminating zone with P >= sigma
  std::set<uint32_t> nodes = GetRecipientAddresses(sigma);
  nodes = FilterAddresses(nodes, replicas);
  nodes = FilterAddress(nodes, srcAddr);

  SendToNodes(message, nodes, type);
}

void RhpmanApp::SendToNodes(Ptr<Packet> message, const std::set<uint32_t> nodes, Stats::Type type) {
  for (auto it = nodes.begin(); it != nodes.end(); ++it) {
    SendMessage(Ipv4Address(*it), message, type);
  }
}

// ================================================
//  generate messages
// ================================================

Ptr<Packet> RhpmanApp::GenerateLookup(
    uint64_t messageID,
    uint64_t dataID,
    double sigma,
    uint32_t srcNode) {
  rhpman::packets::Message message;
  message.set_id(messageID);
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  rhpman::packets::Request* request = message.mutable_request();
  request->set_data_id(dataID);
  request->set_requestor(srcNode);
  request->set_sigma(sigma);

  return GeneratePacket(message);
}

Ptr<Packet> RhpmanApp::GenerateStore(const std::shared_ptr<DataItem> data) {
  rhpman::packets::Message message;
  message.set_id(GenerateMessageID());
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  rhpman::packets::Store* store = message.mutable_store();
  FillDataItem(store->mutable_data(), data);

  return GeneratePacket(message);
}

Ptr<Packet> RhpmanApp::GeneratePing(double profile, double fitness, bool isReplicating) {
  rhpman::packets::Message message;
  message.set_id(GenerateMessageID());
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  rhpman::packets::Ping* ping = message.mutable_ping();
  ping->set_delivery_probability(profile);
  ping->set_fitness(fitness);
  ping->set_replicating_node(isReplicating);

  return GeneratePacket(message);
}

Ptr<Packet> RhpmanApp::GenerateElectionRequest() {
  rhpman::packets::Message message;
  message.set_id(GenerateMessageID());
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  message.mutable_election();
  return GeneratePacket(message);
}

Ptr<Packet> RhpmanApp::GenerateModeChange(uint32_t address, uint32_t newNode) {
  rhpman::packets::Message message;
  message.set_id(GenerateMessageID());
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  rhpman::packets::ModeChange* mode = message.mutable_mode_change();

  mode->set_old_replication_node(address);
  mode->set_new_replication_node(newNode);

  return GeneratePacket(message);
}

Ptr<Packet> RhpmanApp::GenerateTransfer(std::vector<std::shared_ptr<DataItem>> items, bool stepUp) {
  rhpman::packets::Message message;
  message.set_id(GenerateMessageID());
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  rhpman::packets::Transfer* transfer = message.mutable_transfer();
  transfer->set_stepup(stepUp);

  for (auto it = items.begin(); it != items.end(); ++it) {
    FillDataItem(transfer->add_items(), *it);
  }

  return GeneratePacket(message);
}

Ptr<Packet> RhpmanApp::GenerateResponse(uint64_t responseTo, const std::shared_ptr<DataItem> data) {
  rhpman::packets::Message message;
  message.set_id(GenerateMessageID());
  message.set_timestamp(Simulator::Now().GetMilliSeconds());

  rhpman::packets::Response* response = message.mutable_response();
  response->set_request_id(responseTo);

  FillDataItem(response->mutable_data(), data);

  return GeneratePacket(message);
}

static void FillDataItem(rhpman::packets::DataItem* item, const std::shared_ptr<DataItem> data) {
  item->set_data_id(data->getID());
  item->set_owner(data->getOwner());
  item->set_data(data->getPayload(), data->getSize());
  item->set_version(data->getVersion());
}

static std::shared_ptr<DataItem> ToDataItem(const rhpman::packets::DataItem& item) {
  return std::make_shared<DataItem>(item.data_id(), item.owner(), item.data(), item.version());
}

static Ptr<Packet> GeneratePacket(const rhpman::packets::Message message) {
  uint32_t size = message.ByteSizeLong();
  uint8_t* payload = new uint8_t[size];

  if (!message.SerializeToArray(payload, size)) {
    NS_LOG_ERROR("Failed to serialize the message for transmission");
  }

  Ptr<Packet> packet = Create<Packet>(payload, size);
  delete[] payload;

  return packet;
}

static rhpman::packets::Message ParsePacket(const Ptr<Packet> packet) {
  uint32_t size = packet->GetSize();
  uint8_t* payload = new uint8_t[size];
  packet->CopyData(payload, size);

  rhpman::packets::Message message;
  if (!message.ParseFromArray(payload, size)) {
    NS_LOG_WARN("Failed to parse the received packet as an RHPMAN message");
  }
  delete[] payload;

  return message;
}

// ================================================
//  actually send messages
// ================================================

// this will send to all nodes within h hops
void RhpmanApp::BroadcastToNeighbors(Ptr<Packet> packet, Stats::Type type) {
  FloodBroadcast(packet, m_neighborhoodHops, type);
}

// this will send to all nodes within h_r hops
void RhpmanApp::BroadcastToElection(Ptr<Packet> packet, Stats::Type type) {
  FloodBroadcast(packet, m_electionNeighborhoodHops, type);
}

// The IP TTL is ignored for broadcast packets by the ns-3 UDP socket and DSDV never forwards
// limited broadcasts, so a broadcast only ever reaches 1 hop. Flood at the application level
// instead: the message carries the number of hops left and its origin, receivers de-duplicate on
// the message id and re-broadcast it while there are hops remaining.
void RhpmanApp::FloodBroadcast(Ptr<Packet> packet, uint32_t hops, Stats::Type type) {
  rhpman::packets::Message message = ParsePacket(packet);
  message.set_ttl(hops);
  message.set_origin(m_address);

  // ignore this message when a neighbor re-broadcasts it back to us
  FlagIgnoreMessage(message.id());

  m_neighborhood_socket->Send(GeneratePacket(message));
  stats.addSent(type, RhpmanApp::CountExpectedRecipients(hops));
}

void RhpmanApp::ForwardBroadcast(Ptr<Packet> packet) {
  if (m_state != State::RUNNING || m_neighborhood_socket == nullptr) return;

  m_neighborhood_socket->Send(packet);
  stats.addForwarded();
}

// this does not have a TTL restriction, use this for targetted messages
void RhpmanApp::SendMessage(Ipv4Address dest, Ptr<Packet> packet, Stats::Type type) {
  m_socket_recv->SendTo(packet, 0, InetSocketAddress(dest, APPLICATION_PORT));
  stats.addSent(type);
}

// ================================================
//  send messages
// ================================================

// send the broadcast to all h_r nodes to start a new election
void RhpmanApp::SendStartElection() {
  Ptr<Packet> message = GenerateElectionRequest();
  BroadcastToElection(message, Stats::Type::ELECTION_REQUEST);
}

// election pings carry the fitness value that must reach the whole h_r election neighborhood
void RhpmanApp::SendPing(bool election) {
  if (!election && m_min_ping_time > Simulator::Now()) return;

  Ptr<Packet> message =
      GeneratePing(CalculateProfile(), CalculateElectionFitness(), m_role == Role::REPLICATING);

  if (election || m_role == Role::REPLICATING) {
    BroadcastToElection(message, Stats::Type::PING);
  } else {
    BroadcastToNeighbors(message, Stats::Type::PING);
  }

  m_min_ping_time = Simulator::Now() + Seconds(1);
}

// this will take the IP address of the new node to become a replicating node
// if the node is stepping up then this should be set to the current ip
// if the node is stepping down this should be 0
void RhpmanApp::SendRoleChange(uint32_t newReplicationNode) {
  Ptr<Packet> message = GenerateModeChange(m_address, newReplicationNode);
  BroadcastToElection(message, Stats::Type::MODE_CHANGE);
}

void RhpmanApp::SendResponse(
    uint64_t requestID,
    uint32_t nodeID,
    const std::shared_ptr<DataItem> data,
    Stats::Type type) {
  Ptr<Packet> message = GenerateResponse(requestID, data);
  SendMessage(Ipv4Address(nodeID), message, type);
}

// ================================================
//  event schedulers
// ================================================

void RhpmanApp::SchedulePing() {
  if (m_state != State::RUNNING) return;

  SendPing();

  // schedule sending ping broadcast
  m_ping_event = Simulator::Schedule(m_profileDelay, &RhpmanApp::SchedulePing, this);
}

void RhpmanApp::ScheduleExitCheck() {
  if (m_state != State::RUNNING) return;

  ExitCheck();

  // schedule sending replica holder announcement
  m_replica_exit_event = Simulator::Schedule(m_profileDelay, &RhpmanApp::ScheduleExitCheck, this);
}

void RhpmanApp::ScheduleElectionCheck() {
  if (m_state != State::RUNNING) return;

  // schedule checking election results
  m_election_results_event =
      Simulator::Schedule(m_election_period, &RhpmanApp::CheckElectionResults, this);
}

// (re)arm the watchdog, it fires if no replica holder has been heard from for m_peer_timeout
void RhpmanApp::ScheduleElectionWatchdog() {
  if (m_state != State::RUNNING) return;

  m_election_watchdog_event.Cancel();
  m_election_watchdog_event =
      Simulator::Schedule(m_peer_timeout, &RhpmanApp::ElectionWatchdog, this);
}

void RhpmanApp::ScheduleLookupTimeout(uint64_t requestID, uint64_t dataID) {
  if (m_state != State::RUNNING) return;

  m_pendingLookups.insert(requestID);

  // dont schedule any timeout events
  if (m_request_timeout.IsZero()) return;

  EventId event =
      Simulator::Schedule(m_request_timeout, &RhpmanApp::LookupTimeout, this, requestID, dataID);

  m_lookupTimeouts[requestID] = event;
  // m_lookupMapping[requestID] = dataID;
}

void RhpmanApp::ScheduleProfileTimeout(uint32_t nodeID) {
  if (m_state != State::RUNNING) return;

  // EventId e = m_profileTimeouts[nodeID];
  // e.Cancel();

  m_profileTimeouts[nodeID].Cancel();

  m_profileTimeouts[nodeID] =
      Simulator::Schedule(m_peer_timeout, &RhpmanApp::ProfileTimeout, this, nodeID);
}

void RhpmanApp::ScheduleRefreshRoutingTable() {
  if (m_state != State::RUNNING) return;

  RefreshRoutingTable();

  m_table_update_event =
      Simulator::Schedule(m_table_refresh_interval, &RhpmanApp::ScheduleRefreshRoutingTable, this);
}

// ================================================
//  message handlers
// ================================================

// this will handle all the inital messages to be received by the node
// and will delegate the specfic handling to the separate handlers
void RhpmanApp::HandleRequest(Ptr<Socket> socket) {
  Ptr<Packet> packet;
  Address from;
  Address localAddress;

  while ((packet = socket->RecvFrom(from))) {
    socket->GetSockName(localAddress);
    NS_LOG_INFO(
        "At time " << Simulator::Now().GetSeconds() << "s client received " << packet->GetSize()
                   << " bytes from " << InetSocketAddress::ConvertFrom(from).GetIpv4() << " port "
                   << InetSocketAddress::ConvertFrom(from).GetPort());

    uint32_t srcAddress = InetSocketAddress::ConvertFrom(from).GetIpv4().Get();
    rhpman::packets::Message message = ParsePacket(packet);

    if (CheckDuplicateMessage(message.id())) {
      NS_LOG_INFO("already received this message, dropping.");
      stats.incDuplicate();
      continue;
    }
    FlagIgnoreMessage(message.id());

    // flooded broadcasts identify the node that sent them, the sender may only be forwarding it
    uint32_t origin = message.origin() != 0 ? message.origin() : srcAddress;
    if (origin == m_address) continue;

    // keep flooding the broadcast while it has hops left
    if (message.ttl() > 1) {
      rhpman::packets::Message forward = message;
      forward.set_ttl(message.ttl() - 1);
      Simulator::Schedule(
          Seconds(m_forwardJitter->GetValue()),
          &RhpmanApp::ForwardBroadcast,
          this,
          GeneratePacket(forward));
    }

    // switch based on message type
    if (message.has_ping()) {
      stats.incReceived(Stats::Type::PING);
      HandlePing(
          origin,
          message.ping().delivery_probability(),
          message.ping().fitness(),
          message.ping().replicating_node());
    } else if (message.has_mode_change()) {
      stats.incReceived(Stats::Type::MODE_CHANGE);
      HandleModeChange(
          message.mode_change().old_replication_node(),
          message.mode_change().new_replication_node());
    } else if (message.has_election()) {
      stats.incReceived(Stats::Type::ELECTION_REQUEST);
      HandleElectionRequest();
    } else if (message.has_store()) {
      stats.incReceived(Stats::Type::STORE);
      HandleStore(srcAddress, ToDataItem(message.store().data()), packet);
    } else if (message.has_request()) {
      stats.incReceived(Stats::Type::LOOKUP);
      HandleLookup(
          message.request().requestor(),
          message.id(),
          message.request().data_id(),
          message.request().sigma());
    } else if (message.has_response()) {
      stats.incReceived(Stats::Type::LOOKUP_RESPONSE);
      HandleResponse(message.response().request_id(), ToDataItem(message.response().data()));
    } else if (message.has_transfer()) {
      stats.incReceived(Stats::Type::TRANSFER);
      std::vector<std::shared_ptr<DataItem>> items;

      for (auto i = 0; i < message.transfer().items_size(); i++) {
        items.push_back(ToDataItem(message.transfer().items(i)));
      }

      HandleTransfer(items, message.transfer().stepup());
    } else {
      stats.incReceived(Stats::Type::UNKOWN);
      std::cerr << "handling message: other\n";
      NS_LOG_WARN("unknown message type");
    }
  }
}

void RhpmanApp::HandlePing(
    uint32_t nodeID,
    double profile,
    double fitness,
    bool isReplicatingNode) {
  if (nodeID == m_address) return;

  m_peerProfiles[nodeID] = profile;
  m_peerFitness[nodeID] = fitness;
  ScheduleProfileTimeout(nodeID);

  if (isReplicatingNode) {
    // heard from a replica holder, push back the election watchdog
    ScheduleElectionWatchdog();

    // carried data is handed to every replica holder met in the disseminating zone, each item only
    // once per holder (paper 4.1). An empty transfer is only sent when a holder is first met.
    bool isNew = m_replicating_nodes.insert(nodeID).second;
    if (m_zone.find(nodeID) != m_zone.end()) {
      TransferBuffer(nodeID, isNew);
    }
  } else {
    // the node is no longer (or never was) a replica holder
    m_replicating_nodes.erase(nodeID);
  }

  // if the peer has a higher value then the current node, send items in the buffer to that node
  // this is optional
  if (m_optionCarrierForwarding && profile > CalculateProfile()) {
    TransferBuffer(nodeID, true);
  }
}

// this will handle updating the nodes in the replication node list
// step up: old === new             -> insert into list
// step down: new == 0              -> remove from list
// handover: old != new, new != 0   -> remove old from list, insert new into list
// A step down does not trigger an election directly (paper 4.6), the election watchdog will start
// one if no replica holder can be reached for a while.
void RhpmanApp::HandleModeChange(uint32_t oldNode, uint32_t newNode) {
  if (oldNode != newNode) {
    m_replicating_nodes.erase(oldNode);
  }

  if (newNode != 0 && newNode != m_address) {
    m_replicating_nodes.insert(newNode);
    // a replica holder was announced, push back the election watchdog
    ScheduleElectionWatchdog();
  }
}

void RhpmanApp::HandleElectionRequest() {
  // existing replica holders do not take part in a re-election, they only leave the role when they
  // exit the network (paper 4.6)
  if (m_role == Role::REPLICATING) {
    NS_LOG_DEBUG("replica holders do not take part in re-elections");
    return;
  }

  // check if currently running an election
  if (Simulator::Now() < m_min_election_time) {
    NS_LOG_DEBUG("too early to run another election");
    return;
  }

  RunElection();
}

// sigma is the delivery probability of the requesting node and is used for the whole lookup
void RhpmanApp::HandleLookup(uint32_t nodeID, uint64_t requestID, uint64_t dataID, double sigma) {
  std::shared_ptr<DataItem> res = CheckLocalStorage(dataID);

  if (res != NULL) {
    SendResponse(requestID, nodeID, res, Stats::Type::LOOKUP_RESPONSE);
    return;
  }

  // I dont have the answer but ask other nodes if they have it
  RunProbabilisticLookup(requestID, dataID, nodeID, sigma);
}

uint32_t RhpmanApp::HandleTransfer(std::vector<std::shared_ptr<DataItem>> data, bool stepUp) {
  // take over the role first so the handed over data ends up in storage and not the buffer. A node
  // that is low on energy itself would exit again right away and hand the data on in a loop, it
  // only carries the data instead.
  if (stepUp && m_role != Role::REPLICATING && !IsLowBattery()) {
    MakeReplicaHolderNode();
  }

  uint32_t stored = 0;
  for (auto it = data.begin(); it != data.end(); ++it) {
    if (m_role == Role::REPLICATING) {
      if (StoreReplica(*it)) stored++;
      continue;
    }

    // only keep versions that are newer than the one this node already has
    if (GetKnownVersion((*it)->getID()) >= (int64_t)(*it)->getVersion()) continue;
    if (m_storage.HasItem((*it)->getID())) m_storage.ReplaceItem(*it);
    if (CarryItem(*it)) stored++;
  }

  return stored;
}

void RhpmanApp::HandleStore(uint32_t nodeID, std::shared_ptr<DataItem> data, Ptr<Packet> message) {
  // the same data is only handled once, versions that are not newer are discarded (paper 4.1, 4.4)
  if (GetKnownVersion(data->getID()) >= (int64_t)data->getVersion()) return;

  // if it is a replicating node store the data item
  if (m_role == Role::REPLICATING) {
    if (!StoreReplica(data)) {
      NS_LOG_DEBUG("not enough space to store the data item");
    }
    return;
  }

  // keep a stored copy (e.g. of a former replica holder) up to date
  if (m_storage.HasItem(data->getID())) m_storage.ReplaceItem(data);

  SemiProbabilisticSend(message, nodeID, m_forwardingThreshold, Stats::Type::STORE);

  if (CalculateProfile() >= m_carryingThreshold && CarryItem(data)) {
    // the replica holders in the zone just got the data directly, do not hand it to them again
    for (auto node : GetReplicaHoldersInZone()) {
      m_bufferDelivered[data->getID()].insert(node);
    }
  }
}

double RhpmanApp::GetTimeSinceRequest(uint64_t requestID) {
  Time requestTime = m_queryTimes[requestID];
  m_queryTimes.erase(requestID);
  Time now = Simulator::Now();

  return (now - requestTime).GetSeconds();
}

void RhpmanApp::HandleResponse(uint64_t requestID, std::shared_ptr<DataItem> data) {
  if (IsResponsePending(requestID)) {
    stats.queryDelay(GetTimeSinceRequest(requestID));
    m_pendingLookups.erase(requestID);
    SuccessfulLookup(data);
  } else {
    stats.incLate();
  }
}

// ================================================
//   helpers
// ================================================

bool RhpmanApp::IsResponsePending(uint64_t requestID) {
  return m_pendingLookups.find(requestID) != m_pendingLookups.end();
}

bool RhpmanApp::CheckDuplicateMessage(uint64_t messageID) {
  // true if it is in the list
  return m_received_messages.find(messageID) != m_received_messages.end();
}

void RhpmanApp::FlagIgnoreMessage(uint64_t messageID) { m_received_messages.insert(messageID); }

void RhpmanApp::RunProbabilisticLookup(
    uint64_t requestID,
    uint64_t dataID,
    uint32_t srcNode,
    double sigma) {
  // ask the replica holder nodes in the disseminating zone directly
  std::set<uint32_t> replicas = GetReplicaHoldersInZone();
  if (replicas.size() != 0) {
    LookupFromReplicaHolders(dataID, requestID, srcNode, sigma, replicas);
  } else {
    // run semi probabilistic lookup, sigma is the delivery probability of the requesting node
    Ptr<Packet> message = GenerateLookup(requestID, dataID, sigma, srcNode);

    SemiProbabilisticSend(message, srcNode, sigma, Stats::Type::LOOKUP);
  }
}

void RhpmanApp::RunElection() {
  m_min_election_time = Simulator::Now() + m_election_cooldown;

  SendPing(true);  // share this nodes fitness with the h_r election neighborhood
  ScheduleElectionCheck();
}

void RhpmanApp::ChangeRole(Role newRole) {
  if (m_role != Role::REPLICATING && newRole == Role::REPLICATING) {
    MakeReplicaHolderNode();
  } else if (m_role == Role::REPLICATING && newRole != Role::REPLICATING) {
    MakeNonReplicaHolderNode();
  }
}

// this helper will convert the new role to the ip address that should be sent
void RhpmanApp::MakeReplicaHolderNode() {
  m_role = Role::REPLICATING;
  SendRoleChange(m_address);
  ScheduleExitCheck();
  stats.incStepUp();
}

// this helper will convert the new role to the ip address that should be sent
void RhpmanApp::MakeNonReplicaHolderNode() {
  m_role = Role::NON_REPLICATING;
  m_replica_exit_event.Cancel();
  stats.incStepDown();

  // hand the stored data over to the fittest node within h hops (paper 4.6), if there is no such
  // node just step down, there is nobody to give the data to.
  uint32_t newReplicaNode = GetNextBestReplicaNode();
  SendRoleChange(newReplicaNode);
  if (newReplicaNode != 0) {
    TransferStorage(newReplicaNode, true);
  }
}

// this will send the synchonous data lookup requests to all of the known replica holder nodes
void RhpmanApp::LookupFromReplicaHolders(
    uint64_t dataID,
    uint64_t requestID,
    uint32_t srcNode,
    double sigma,
    const std::set<uint32_t> replicas) {
  Ptr<Packet> message = GenerateLookup(requestID, dataID, sigma, srcNode);
  SendToNodes(message, replicas, Stats::Type::LOOKUP);
}

// the known replica holders that are within the disseminating zone (h hops)
std::set<uint32_t> RhpmanApp::GetReplicaHoldersInZone() const {
  std::set<uint32_t> replicas;
  for (auto node : m_replicating_nodes) {
    if (m_zone.find(node) != m_zone.end()) replicas.insert(node);
  }
  return replicas;
}

// this will generate the ID value to use for the requests this is a static function that should be
// called to generate all the ids to ensure they are unique
uint64_t RhpmanApp::GenerateMessageID() {
  static uint64_t id = 0;
  return ++id;
}

std::set<uint32_t> RhpmanApp::GetRecipientAddresses(double sigma) {
  std::set<uint32_t> addresses;

  for (auto it = m_peerProfiles.begin(); it != m_peerProfiles.end(); ++it) {
    if (it->second >= sigma && m_zone.find(it->first) != m_zone.end()) {
      addresses.insert(it->first);
    }
  }

  return addresses;
}

std::set<uint32_t> RhpmanApp::FilterAddresses(
    const std::set<uint32_t> addresses,
    const std::set<uint32_t> exclude) {
  std::set<uint32_t> filtered = addresses;

  for (auto address : exclude) {
    if (filtered.find(address) != filtered.end()) filtered.erase(address);
  }

  return filtered;
}

std::set<uint32_t> RhpmanApp::FilterAddress(const std::set<uint32_t> addresses, uint32_t exclude) {
  std::set<uint32_t> filtered = addresses;

  if (filtered.find(exclude) != filtered.end()) filtered.erase(exclude);

  return filtered;
}

// hand the carried items that were not given to this node yet over to it, the items stay in the
// buffer so they can still be delivered to other receivers (paper 4.1). An empty transfer is only
// sent when allowed and the OptionalNoEmptyTransfers option is not set.
void RhpmanApp::TransferBuffer(uint32_t nodeID, bool allowEmpty) {
  std::vector<std::shared_ptr<DataItem>> items;
  for (auto& item : m_buffer.GetAll()) {
    auto delivered = m_bufferDelivered.find(item->getID());
    if (delivered == m_bufferDelivered.end() || delivered->second.count(nodeID) == 0) {
      items.push_back(item);
    }
  }

  if (items.empty() && (m_optionalNoEmptyTransfers || !allowEmpty)) return;

  Ptr<Packet> message = GenerateTransfer(items, false);
  SendMessage(Ipv4Address(nodeID), message, Stats::Type::TRANSFER);

  for (auto& item : items) {
    m_bufferDelivered[item->getID()].insert(nodeID);
  }
}

void RhpmanApp::TransferStorage(uint32_t nodeID, bool stepUp) {
  SendStorage(nodeID, StorageType::STORAGE, stepUp);
}

void RhpmanApp::SendStorage(uint32_t nodeID, StorageType type, bool stepUp) {
  if (m_optionalNoEmptyTransfers) {
    if (type == StorageType::BUFFER && m_buffer.Count() == 0) return;
    if (type == StorageType::STORAGE && m_storage.Count() == 0) return;
  }

  Ptr<Packet> message = GenerateTransfer(
      type == StorageType::BUFFER ? m_buffer.GetAll() : m_storage.GetAll(),
      stepUp);
  SendMessage(Ipv4Address(nodeID), message, Stats::Type::TRANSFER);
}

void RhpmanApp::Setup() {
  Ptr<energy::EnergySourceContainer> sources = GetNode()->GetObject<energy::EnergySourceContainer>();
  energySource = sources != nullptr && sources->GetN() > 0 ? sources->Get(0) : nullptr;
  m_address = GetID();
}
// ================================================
//  calculation helpers
// ================================================

double RhpmanApp::GetWeightedStorageSpace() const { return m_ws * m_storage.PercentFree(); }

double RhpmanApp::GetEnergyLevel() const {
  // no energy model installed (--energyModel=none): always fully charged
  if (energySource == nullptr) return 1.0;
  // EnergySource::GetEnergyFraction() is documented as [0, 1], but
  // GenericBatteryModel (which replaced LiIonEnergySource in ns-3.46) returns
  // its state of charge as a percentage, so normalise it back to [0, 1].
  if (DynamicCast<energy::GenericBatteryModel>(energySource) != nullptr) {
    return energySource->GetEnergyFraction() / 100.0;
  }
  return energySource->GetEnergyFraction();
}
// below the low power threshold a replica holder exits the role (paper 4.6)
bool RhpmanApp::IsLowBattery() const { return GetEnergyLevel() < m_low_power_threshold; }

double RhpmanApp::GetWeightedEnergyLevel() const { return m_we * GetEnergyLevel(); }

double RhpmanApp::CalculateElectionFitness() const {
  // U_cdc is 0 / 0 for a node that had no neighbors at all in the last T seconds, which is also the
  // case for every node until its routing table has converged. Such a node does not have a stable
  // neighborhood, so rate it as the most mobile instead of letting M = 0 make it the fittest node.
  double changeDegree = m_peerTable.HadNeighbors() ? CalculateChangeDegree() : 1;

  // f = C / M. A node whose neighborhood did not change at all (M = 0) is the most stable, clamp M
  // to a value smaller than any real change degree so it still wins over mobile nodes but nodes
  // that are equally stable are still ordered by their capacity.
  const double minChangeDegree = 1e-6;
  double capacity = GetWeightedStorageSpace() + GetWeightedEnergyLevel();

  return capacity / std::max(changeDegree, minChangeDegree);
}

void RhpmanApp::PowerLossHandler() {
  // this call back will be called over and over again while there is no power
  // only handle the event once
  if (m_lowBattery) return;
  m_lowBattery = true;

  stats.incPowerloss();
  std::cerr << "Node: " << GetNode()->GetId() << " lost power at: " << Simulator::Now().GetSeconds()
            << "\n";

  // the node is exiting the network, try to hand over its data first (paper 4.6)
  if (m_state == State::RUNNING && m_role == Role::REPLICATING) {
    MakeNonReplicaHolderNode();
  }
}

void RhpmanApp::PowerRechargedHandler() {
  if (!m_lowBattery) return;
  m_lowBattery = false;

  stats.incPowerRecharge();
  std::cerr << "Node: " << GetNode()->GetId()
            << " regained power at: " << Simulator::Now().GetSeconds() << "\n";
}

// this is the value of P_ij
double RhpmanApp::CalculateProfile() const {
  if (m_role == Role::REPLICATING) return 1;

  return m_wcdc * CalculateChangeDegree() + m_wcol * CalculateColocation();
}

// this is the U_cdc value
double RhpmanApp::CalculateChangeDegree() const { return m_peerTable.ComputeChangeDegree(); }

// this is the U_col value
// it is 1 if there is a replication node within h, 0 otherwise
double RhpmanApp::CalculateColocation() const {
  if (m_role == Role::REPLICATING) return 1;

  return GetReplicaHoldersInZone().size() == 0 ? 0 : 1;
}

// ================================================
//  Scheduled event handlers
// ================================================

void RhpmanApp::ExitCheck() {
  NS_LOG_FUNCTION(this);

  if (m_role != Role::REPLICATING) return;

  if (IsLowBattery()) {
    MakeNonReplicaHolderNode();
  }
}

// this will call the lookup failed callback for the request
void RhpmanApp::LookupTimeout(uint64_t requestID, uint64_t dataID) {
  NS_LOG_FUNCTION(this);

  if (IsResponsePending(requestID)) {
    // std::map<uint64_t, uint64_t>::iterator dataMapping;
    // dataMapping = m_lookupMapping.find(requestID);
    m_pendingLookups.erase(requestID);

    FailedLookup(dataID);
  }
}

// this event must be canceled / restarted whenever a 'ping' is received from one of the replicating
// nodes do not schedule this if current node is a replicating node if this triggers then start an
// election
void RhpmanApp::TriggerElection() {
  // check if currently running an election
  if (Simulator::Now() < m_min_election_time) {
    NS_LOG_DEBUG("too early to run another election");
    return;
  }

  // only start an election if this node can not reach any replica holder (paper 4.6)
  if (m_role == Role::REPLICATING || m_replicating_nodes.size() > 0) {
    NS_LOG_DEBUG("Still have replicating nodes in list, dont run election");
    return;
  }

  NS_LOG_DEBUG("Cant connect to any replicating nodes, triggering an election");

  SendStartElection();
  RunElection();
}

void RhpmanApp::ElectionWatchdog() {
  TriggerElection();
  ScheduleElectionWatchdog();
}

void RhpmanApp::CancelEventMap(std::map<uint32_t, EventId> events) {
  for (auto it = events.begin(); it != events.end(); ++it) {
    it->second.Cancel();
  }
}

void RhpmanApp::CancelEventMap(std::map<uint64_t, EventId> events) {
  for (auto it = events.begin(); it != events.end(); ++it) {
    it->second.Cancel();
  }
}

// this will be triggered after an election delay to check to see if the current node should become
// a replication node announce to all the other nodes the results if the status is changing
void RhpmanApp::CheckElectionResults() {
  // a replica holder is not a candidate in a re-election and is never demoted by one (paper 4.6)
  if (m_role == Role::REPLICATING) return;

  Role newRole = GetNewRole();
  ChangeRole(newRole);
}

RhpmanApp::Role RhpmanApp::GetNewRole() {
  // the node with the highest fitness in the h_r neighborhood wins, ties go to the lowest address
  // so that exactly one of the tied nodes becomes a replica holder. The peer values were reported
  // up to an election period ago and the energy level keeps draining, so fitness values within a
  // small relative tolerance are treated as equal, otherwise every node would compare its current
  // (slightly lower) fitness against the older values of its peers and nobody would win.
  // a node that is about to leave the network would hand the role straight back (paper 4.6)
  if (IsLowBattery()) return Role::NON_REPLICATING;

  // replicating nodes are spaced at least h_r hops apart (paper 4.2) and an election is only needed
  // where no replica holder can be accessed (paper 4.6). A node that knows a replica holder in its
  // h_r neighborhood (they flood their pings and role changes h_r hops) keeps sharing its fitness
  // but does not step up.
  if (!m_replicating_nodes.empty()) return Role::NON_REPLICATING;

  const double tolerance = 1e-3;
  double myFitness = CalculateElectionFitness();
  for (auto it = m_peerFitness.begin(); it != m_peerFitness.end(); ++it) {
    bool tied = std::fabs(myFitness - it->second) <= tolerance * std::max(myFitness, it->second) ||
                isEqual(myFitness, it->second);
    if ((!tied && myFitness < it->second) || (tied && it->first < m_address)) {
      return Role::NON_REPLICATING;
    }
  }

  return Role::REPLICATING;
}

// the fittest known node within h hops, 0 if there is no candidate
uint32_t RhpmanApp::GetNextBestReplicaNode() {
  double fitness = 0;
  uint32_t node = 0;
  for (auto it = m_peerFitness.begin(); it != m_peerFitness.end(); ++it) {
    if (it->first == m_address || m_zone.find(it->first) == m_zone.end()) continue;

    if (node == 0 || fitness < it->second) {
      fitness = it->second;
      node = it->first;
    }
  }

  return node;
}

// this will remove the nodes information from the probabilistic table
void RhpmanApp::ProfileTimeout(uint32_t nodeID) {
  m_peerProfiles.erase(nodeID);
  m_peerFitness.erase(nodeID);

  // only losing a replica holder can leave this node without access to one
  if (m_replicating_nodes.erase(nodeID) != 0) {
    TriggerElection();
  }
}

// ================================================
// storage functions
// ================================================

std::shared_ptr<DataItem> RhpmanApp::CheckLocalStorage(uint64_t dataID) {
  // check cache
  std::shared_ptr<DataItem> item = m_storage.GetItem(dataID);
  if (item != NULL) {
    return item;
  }

  if (m_optionalCheckBuffer) {
    // check the data items in the buffer
    item = m_buffer.GetItem(dataID);
    if (item != NULL) {
      return item;
    }
  }
  return NULL;
}

// the newest version of the item this node has seen (stored, carried or held back), -1 if none
int64_t RhpmanApp::GetKnownVersion(uint64_t dataID) const {
  int64_t version = -1;

  for (const Storage* store : {&m_storage, &m_buffer}) {
    if (store->HasItem(dataID)) {
      version = std::max<int64_t>(version, store->GetItem(dataID)->getVersion());
    }
  }

  auto pending = m_outOfOrder.find(dataID);
  if (pending != m_outOfOrder.end() && !pending->second.empty()) {
    version = std::max<int64_t>(version, pending->second.rbegin()->first);
  }

  return version;
}

// a replica holder applies the updates of an item in ascending version order, updates that arrive
// before the versions in between are held back until the gap is filled (paper 4.4).
// true if the item was stored or held back
bool RhpmanApp::StoreReplica(std::shared_ptr<DataItem> data) {
  std::shared_ptr<DataItem> current = m_storage.GetItem(data->getID());

  if (current == nullptr) {
    // the first copy this node gets, there is nothing to order it against
    if (!m_storage.StoreItem(data)) return false;
    ApplyOutOfOrder(data->getID());
    return true;
  }

  if (data->getVersion() <= current->getVersion()) return false;

  if (data->getVersion() == current->getVersion() + 1) {
    m_storage.ReplaceItem(data);
    ApplyOutOfOrder(data->getID());
    return true;
  }

  HoldOutOfOrder(data);
  return true;
}

void RhpmanApp::HoldOutOfOrder(std::shared_ptr<DataItem> data) {
  std::map<uint32_t, std::shared_ptr<DataItem>>& pending = m_outOfOrder[data->getID()];
  pending[data->getVersion()] = data;

  // the buffer is small, when it is full stop waiting for the missing versions
  if (pending.size() > m_outOfOrderBufferSize) {
    SkipMissingVersions(data->getID(), pending.begin()->first);
    return;
  }

  // the missing versions might never arrive, only wait for them for a while
  if (!m_outOfOrderTimeout.IsZero()) {
    Simulator::Schedule(
        m_outOfOrderTimeout,
        &RhpmanApp::SkipMissingVersions,
        this,
        data->getID(),
        data->getVersion());
  }
}

// apply the held back updates that directly follow the stored version
void RhpmanApp::ApplyOutOfOrder(uint64_t dataID) {
  auto found = m_outOfOrder.find(dataID);
  if (found == m_outOfOrder.end()) return;

  std::map<uint32_t, std::shared_ptr<DataItem>>& pending = found->second;
  std::shared_ptr<DataItem> current = m_storage.GetItem(dataID);

  while (current != nullptr && !pending.empty() &&
         pending.begin()->first <= current->getVersion() + 1) {
    if (pending.begin()->first == current->getVersion() + 1) {
      m_storage.ReplaceItem(pending.begin()->second);
      current = pending.begin()->second;
    }
    pending.erase(pending.begin());
  }

  if (pending.empty()) m_outOfOrder.erase(found);
}

// stop waiting for the versions missing before uptoVersion, the held back updates up to that
// version are applied in order
void RhpmanApp::SkipMissingVersions(uint64_t dataID, uint32_t uptoVersion) {
  while (true) {
    auto found = m_outOfOrder.find(dataID);
    if (found == m_outOfOrder.end() || found->second.empty()) break;
    if (found->second.begin()->first > uptoVersion) break;

    std::shared_ptr<DataItem> next = found->second.begin()->second;
    found->second.erase(found->second.begin());

    std::shared_ptr<DataItem> current = m_storage.GetItem(dataID);
    if (current != nullptr && next->getVersion() > current->getVersion()) {
      m_storage.ReplaceItem(next);
    }
    ApplyOutOfOrder(dataID);
  }

  auto found = m_outOfOrder.find(dataID);
  if (found != m_outOfOrder.end() && found->second.empty()) m_outOfOrder.erase(found);
}

// carry the item in the buffer, a newer version replaces the carried one and has to be delivered
// again. The buffer is managed first come first served (paper 4.1): when it is full the item that
// arrived first is dropped to make space.
bool RhpmanApp::CarryItem(std::shared_ptr<DataItem> data) {
  if (!m_buffer.HasItem(data->getID()) && m_buffer.GetFreeSpace() == 0) {
    uint64_t oldest = m_buffer.GetOldestID();
    m_buffer.RemoveItem(oldest);
    m_bufferDelivered.erase(oldest);
  }

  m_bufferDelivered.erase(data->getID());
  return m_buffer.ReplaceItem(data);
}

std::string RhpmanApp::GetRoutingTableString() {
  Ptr<Ipv4> ipv4 = GetNode()->GetObject<Ipv4>();
  Ptr<Ipv4RoutingProtocol> table = ipv4->GetRoutingProtocol();
  NS_ASSERT(table);

  std::ostringstream ss;
  table->PrintRoutingTable(Create<OutputStreamWrapper>(&ss));

  return ss.str();
}

uint32_t RhpmanApp::CountExpectedRecipients(uint32_t hops) {
  return Table::GetNeighbors(GetRoutingTableString(), hops).size();
}

void RhpmanApp::RefreshRoutingTable() {
  m_peerTable.UpdateTable(GetRoutingTableString());
  m_zone = m_peerTable.GetCurrentNeighbors();
}

void RhpmanApp::CleanUp() { google::protobuf::ShutdownProtobufLibrary(); }

void RhpmanApp::SuccessfulLookup(std::shared_ptr<DataItem> data) {
  stats.incSuccess();

  // the node remembers the version of its last successful access, getting an older version means
  // the data is stale (paper 4.4)
  auto last = m_lastAccessedVersion.find(data->getID());
  if (last != m_lastAccessedVersion.end() && data->getVersion() < last->second) {
    stats.incStale();
  } else {
    m_lastAccessedVersion[data->getID()] = data->getVersion();
  }

  if (!m_success.IsNull()) m_success(data);
}

void RhpmanApp::FailedLookup(uint64_t dataID) {
  stats.incFailed();
  if (!m_failed.IsNull()) m_failed(dataID);
}

}  // namespace rhpman

std::ostream& operator<<(std::ostream& os, rhpman::RhpmanApp::Role role) {
  switch (role) {
    case rhpman::RhpmanApp::Role::REPLICATING:
      os << "REPLICATING";
      break;
    case rhpman::RhpmanApp::Role::NON_REPLICATING:
      os << "NON_REPLICATING";
      break;
  }
  return os;
}
