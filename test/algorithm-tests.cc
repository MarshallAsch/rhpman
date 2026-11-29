/// \file algorithm-tests.cc
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief Regression tests for the RHPMAN protocol / election logic.
///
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
///
#include "algorithm-tests.h"

// These tests poke at RhpmanApp internals. clang flags redefining a keyword
// (-Wkeyword-macro, an error under ns-3 warnings-as-errors), so the test-only
// access hack is scoped to these includes.
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#include "../model/dataItem.h"
#include "../model/rhpman.h"
#include "../model/table.h"
#undef private
#ifdef __clang__
#pragma clang diagnostic pop
#endif

#include <cfloat>

#include "ns3/basic-energy-source-helper.h"
#include "ns3/double.h"
#include "ns3/dsdv-helper.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/ipv4-address-helper.h"
#include "ns3/mobility-helper.h"
#include "ns3/simple-channel.h"
#include "ns3/simple-net-device.h"
#include "ns3/uinteger.h"
#include "ns3/wifi-radio-energy-model-helper.h"
#include "ns3/yans-wifi-helper.h"

#include "ns3/rhpman-helper.h"

using namespace ns3;
using namespace rhpman;

// a RhpmanApp installed on a node with an IPv4 address, sockets and an energy source but which is
// not started, so that handlers that send packets can be called directly
static Ptr<RhpmanApp> CreateTestApp() {
  Ptr<Node> node = CreateObject<Node>();
  Ptr<SimpleNetDevice> device = CreateObject<SimpleNetDevice>();
  device->SetAddress(Mac48Address::Allocate());
  device->SetChannel(CreateObject<SimpleChannel>());
  node->AddDevice(device);

  InternetStackHelper internet;
  internet.Install(node);
  Ipv4AddressHelper addresses;
  // every test node gets its own subnet so the global address generator never sees a collision
  static uint32_t subnet = 100;
  addresses.SetBase(Ipv4Address((10u << 24) | (++subnet << 16)), "255.255.0.0");
  addresses.Assign(NetDeviceContainer(device));

  BasicEnergySourceHelper energy;
  energy.Install(node);

  Ptr<RhpmanApp> app = CreateObject<RhpmanApp>();
  // never started by the simulator, there is no radio energy model
  app->SetStartTime(Seconds(1e6));
  node->AddApplication(app);
  app->Setup();
  app->m_socket_recv = app->SetupSocket(APPLICATION_PORT, 0);
  app->m_neighborhood_socket = app->SetupSocket(APPLICATION_PORT, 2);
  app->m_storage.Init(10);
  app->m_buffer.Init(10);
  app->m_forwardJitter = CreateObject<UniformRandomVariable>();

  return app;
}

static std::shared_ptr<DataItem> Item(uint64_t id, uint32_t version = 0) {
  return std::make_shared<DataItem>(id, 50, "1234567890", version);
}

static uint32_t StoredVersion(Ptr<RhpmanApp> app, uint64_t id) {
  return app->m_storage.GetItem(id)->getVersion();
}

FloodedPingReachesNeighborhood::FloodedPingReachesNeighborhood()
    : TestCase("broadcasts are flooded h hops and no further") {}
CarrierDeliversEachItemOncePerHolder::CarrierDeliversEachItemOncePerHolder()
    : TestCase("a carrier hands each item over once to every replica holder it meets") {}
PingNonReplicatingRemovesReplica::PingNonReplicatingRemovesReplica()
    : TestCase("a non replicating ping removes the node from the replica holders") {}
PingFromReplicaRearmsWatchdog::PingFromReplicaRearmsWatchdog()
    : TestCase("a ping from a replica holder re-arms the election watchdog") {}
TransferStepUpStoresInStorage::TransferStepUpStoresInStorage()
    : TestCase("data handed over on step up is stored in storage") {}
NextBestReplicaNoCandidate::NextBestReplicaNoCandidate()
    : TestCase("next best replica node only considers peers in the zone") {}
StepDownWithoutCandidateSendsNoTransfer::StepDownWithoutCandidateSendsNoTransfer()
    : TestCase("stepping down without a candidate does not transfer to 0.0.0.0") {}
PowerLossHandledOnce::PowerLossHandledOnce()
    : TestCase("power loss is handled once and a replica steps down") {}
ElectionFitnessFiniteWhenStable::ElectionFitnessFiniteWhenStable()
    : TestCase("fitness of a stable node is finite and ordered by capacity") {}
ElectionTieBrokenByAddress::ElectionTieBrokenByAddress()
    : TestCase("election ties produce exactly one winner") {}
NoElectionWhenReplicaKnown::NoElectionWhenReplicaKnown()
    : TestCase("no election is started while a replica holder is known") {}
NoElectionOnNonReplicaPeerTimeout::NoElectionOnNonReplicaPeerTimeout()
    : TestCase("a non replica peer timing out does not start an election") {}
NoElectionOnStepDownAnnouncement::NoElectionOnStepDownAnnouncement()
    : TestCase("a step down announcement does not start an election") {}
CarryAtCarryingThreshold::CarryAtCarryingThreshold()
    : TestCase("data is carried when P is equal to tau") {}
LookupUsesRequestSigma::LookupUsesRequestSigma()
    : TestCase("forwarded lookups use the sigma of the requesting node") {}
ColocationRequiresReplicaInZone::ColocationRequiresReplicaInZone()
    : TestCase("colocation only counts replica holders within h hops") {}
LookupOnlyToReplicasInZone::LookupOnlyToReplicasInZone()
    : TestCase("lookups are only sent directly to replica holders in the zone") {}
TableWithoutHistory::TableWithoutHistory()
    : TestCase("a table without history does not divide by 0") {}
PeerTableSizedForProfileDelay::PeerTableSizedForProfileDelay()
    : TestCase("change degree compares against the table from T seconds ago") {}
StopTwiceCountsPendingOnce::StopTwiceCountsPendingOnce()
    : TestCase("stopping twice only counts pending lookups once") {}
ForwardedCountsAsTransmissionOnly::ForwardedCountsAsTransmissionOnly()
    : TestCase("a forwarded broadcast is a transmission but not a new message") {}
SaveBeforeStartKeepsItem::SaveBeforeStartKeepsItem()
    : TestCase("saving before the app starts keeps the item") {}
DataItemVersionSerialized::DataItemVersionSerialized()
    : TestCase("the version of a data item is sent in the messages") {}
ReplicaKeepsNewestVersion::ReplicaKeepsNewestVersion()
    : TestCase("a replica holder only replaces an item with a newer version") {}
ReplicaBuffersOutOfOrderUpdates::ReplicaBuffersOutOfOrderUpdates()
    : TestCase("out of sequence updates wait for the missing versions") {}
OutOfOrderGapSkippedWhenFull::OutOfOrderGapSkippedWhenFull()
    : TestCase("a full out of sequence buffer stops waiting for the gap") {}
OutOfOrderGapSkippedAfterTimeout::OutOfOrderGapSkippedAfterTimeout()
    : TestCase("out of sequence updates are applied after the timeout") {}
CarrierKeepsNewestVersion::CarrierKeepsNewestVersion()
    : TestCase("a carrier forwards and carries only newer versions") {}
OwnerUpdateIsDisseminated::OwnerUpdateIsDisseminated()
    : TestCase("an owner update replaces its copy and is disseminated") {}
StaleLookupCounted::StaleLookupCounted()
    : TestCase("getting an older version than the last access counts as stale") {}
CarrierIgnoresHolderOutsideZone::CarrierIgnoresHolderOutsideZone()
    : TestCase("carried data is only handed to replica holders in the zone") {}
CarrierEmptyTransferOnlyOnFirstContact::CarrierEmptyTransferOnlyOnFirstContact()
    : TestCase("empty transfers are only sent on first contact") {}
CarrierBufferFcfs::CarrierBufferFcfs()
    : TestCase("a full carrier buffer drops the item that arrived first") {}
ReplicaIgnoresElectionRequest::ReplicaIgnoresElectionRequest()
    : TestCase("replica holders do not take part in a re-election") {}
ReplicaNotDemotedByElection::ReplicaNotDemotedByElection()
    : TestCase("a replica holder is never demoted by an election") {}
KnownReplicaBlocksStepUp::KnownReplicaBlocksStepUp()
    : TestCase("a node that knows a replica holder within h_r hops does not step up") {}
LowBatteryNotElected::LowBatteryNotElected()
    : TestCase("a node below the low power threshold is not elected") {}
IsolatedNodeNotFittest::IsolatedNodeNotFittest()
    : TestCase("a node without neighbors is rated as the most mobile, not the most stable") {}
LowBatteryRefusesHandover::LowBatteryRefusesHandover()
    : TestCase("a node below the low power threshold carries handed over data instead") {}

// 4 nodes in a line 15m apart with a 20m radio range, so each node only reaches its direct
// neighbors. With h = h_r = 2 node 0 must learn about nodes 1 and 2 but not node 3.
void FloodedPingReachesNeighborhood::DoRun(void) {
  NodeContainer nodes;
  nodes.Create(4);

  MobilityHelper mobility;
  mobility.SetPositionAllocator(
      "ns3::GridPositionAllocator",
      "GridWidth",
      UintegerValue(4),
      "DeltaX",
      DoubleValue(15),
      "DeltaY",
      DoubleValue(15));
  mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
  mobility.Install(nodes);

  YansWifiPhyHelper phy;
  auto channel = YansWifiChannelHelper::Default();
  channel.AddPropagationLoss("ns3::RangePropagationLossModel", "MaxRange", DoubleValue(20));
  phy.SetChannel(channel.Create());
  WifiMacHelper mac;
  mac.SetType("ns3::AdhocWifiMac");
  WifiHelper wifi;
  wifi.SetStandard(WIFI_STANDARD_80211b);
  NetDeviceContainer devices = wifi.Install(phy, mac, nodes);

  energy::EnergySourceContainer sources = InstallLiIonEnergySource(nodes);
  WifiRadioEnergyModelHelper radioEnergy;
  radioEnergy.Install(devices, sources);

  InternetStackHelper internet;
  DsdvHelper dsdv;
  internet.SetRoutingHelper(dsdv);
  internet.Install(nodes);
  Ipv4AddressHelper addresses;
  addresses.SetBase("10.2.0.0", "255.255.0.0");
  addresses.Assign(devices);

  RhpmanAppHelper rhpman;
  rhpman.SetAttribute("NeighborhoodSize", UintegerValue(2));
  rhpman.SetAttribute("ElectionNeighborhoodSize", UintegerValue(2));
  rhpman.SetAttribute("ProfileUpdateDelay", TimeValue(Seconds(1)));
  rhpman.SetAttribute("PeerTimeout", TimeValue(Seconds(30)));
  ApplicationContainer apps = rhpman.Install(nodes);
  // stagger the start so the periodic pings of neighbors do not collide
  for (uint32_t i = 0; i < apps.GetN(); i++) {
    apps.Get(i)->SetStartTime(Seconds(0.1 * i));
  }
  apps.Stop(Seconds(10));

  Simulator::Stop(Seconds(10));
  Simulator::Run();

  Ptr<RhpmanApp> first = DynamicCast<RhpmanApp>(apps.Get(0));
  std::vector<uint32_t> ids;
  for (uint32_t i = 0; i < apps.GetN(); i++) {
    ids.push_back(DynamicCast<RhpmanApp>(apps.Get(i))->m_address);
  }

  NS_TEST_EXPECT_MSG_EQ(first->m_peerProfiles.count(ids[1]), 1, "1 hop neighbor is known");
  NS_TEST_EXPECT_MSG_EQ(first->m_peerProfiles.count(ids[2]), 1, "2 hop neighbor is known");
  NS_TEST_EXPECT_MSG_EQ(first->m_peerProfiles.count(ids[3]), 0, "3 hop node is out of scope");

  Simulator::Destroy();
}

void CarrierDeliversEachItemOncePerHolder::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_buffer.StoreItem(Item(1));
  app->m_zone.insert(100);
  app->m_zone.insert(101);
  uint64_t transfers = Stats().getSent(Stats::Type::TRANSFER);

  app->HandlePing(100, 1, 1, true);

  NS_TEST_EXPECT_MSG_EQ(app->m_replicating_nodes.count(100), 1, "replica holder is remembered");
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 1, "one transfer");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.Count(), 1, "the carried item stays in the buffer");

  // meeting the same replica holder again does not hand the same item over again
  app->HandlePing(100, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 1, "no new items");

  // a new item is handed to the holder that was already met, but only the new item
  app->CarryItem(Item(2));
  app->HandlePing(100, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 2, "new item sent");
  NS_TEST_EXPECT_MSG_EQ(app->m_bufferDelivered[2].count(100), 1, "item 2 delivered to 100");

  // another replica holder gets all of the carried items
  app->HandlePing(101, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 3, "second holder");
  NS_TEST_EXPECT_MSG_EQ(app->m_bufferDelivered[1].count(101), 1, "item 1 delivered to 101");
  NS_TEST_EXPECT_MSG_EQ(app->m_bufferDelivered[2].count(101), 1, "item 2 delivered to 101");

  Simulator::Destroy();
}

void PingNonReplicatingRemovesReplica::DoRun(void) {
  RhpmanApp rhpman;
  rhpman.m_replicating_nodes.insert(100);

  rhpman.HandlePing(100, 0.2, 1, false);

  NS_TEST_EXPECT_MSG_EQ(rhpman.m_replicating_nodes.count(100), 0, "no longer a replica holder");
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_peerProfiles.count(100), 1, "still a peer");
}

void PingFromReplicaRearmsWatchdog::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_state = RhpmanApp::State::RUNNING;
  app->m_peer_timeout = Seconds(10);
  app->m_optionalNoEmptyTransfers = true;

  app->ScheduleElectionWatchdog();
  NS_TEST_EXPECT_MSG_EQ(app->m_election_watchdog_event.IsPending(), true, "watchdog is armed");

  app->HandlePing(100, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(
      app->m_election_watchdog_event.IsPending(),
      true,
      "watchdog is still armed after hearing from a replica holder");

  app->m_state = RhpmanApp::State::STOPPED;
  Simulator::Destroy();
}

void TransferStepUpStoresInStorage::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  std::vector<std::shared_ptr<DataItem>> items = {Item(1), Item(2)};

  uint32_t stored = app->HandleTransfer(items, true);

  NS_TEST_EXPECT_MSG_EQ(stored, 2, "both items stored");
  NS_TEST_EXPECT_MSG_EQ(app->GetRole(), RhpmanApp::Role::REPLICATING, "node stepped up");
  NS_TEST_EXPECT_MSG_EQ(app->m_storage.Count(), 2, "items are in storage");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.Count(), 0, "items are not in the buffer");

  Simulator::Destroy();
}

void NextBestReplicaNoCandidate::DoRun(void) {
  RhpmanApp rhpman;
  NS_TEST_EXPECT_MSG_EQ(rhpman.GetNextBestReplicaNode(), 0, "no peers, no candidate");

  rhpman.m_peerFitness[100] = 5;
  NS_TEST_EXPECT_MSG_EQ(rhpman.GetNextBestReplicaNode(), 0, "peer is not within h hops");

  rhpman.m_zone.insert(200);
  rhpman.m_peerFitness[200] = 0;
  NS_TEST_EXPECT_MSG_EQ(rhpman.GetNextBestReplicaNode(), 200, "peer with 0 fitness is a candidate");

  rhpman.m_zone.insert(300);
  rhpman.m_peerFitness[300] = 2;
  NS_TEST_EXPECT_MSG_EQ(rhpman.GetNextBestReplicaNode(), 300, "fittest peer in the zone");
}

void StepDownWithoutCandidateSendsNoTransfer::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_role = RhpmanApp::Role::REPLICATING;
  app->m_storage.StoreItem(Item(1));
  uint64_t transfers = Stats().getSent(Stats::Type::TRANSFER);

  app->MakeNonReplicaHolderNode();

  NS_TEST_EXPECT_MSG_EQ(app->GetRole(), RhpmanApp::Role::NON_REPLICATING, "stepped down");
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers, "nobody to transfer to");

  Simulator::Destroy();
}

void PowerLossHandledOnce::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_state = RhpmanApp::State::RUNNING;
  app->m_role = RhpmanApp::Role::REPLICATING;
  uint64_t losses = Stats().getPowerloss();

  app->PowerLossHandler();
  app->PowerLossHandler();

  NS_TEST_EXPECT_MSG_EQ(Stats().getPowerloss(), losses + 1, "power loss counted once");
  NS_TEST_EXPECT_MSG_EQ(
      app->GetRole(),
      RhpmanApp::Role::NON_REPLICATING,
      "replica holder steps down when it loses power");

  uint64_t recharges = Stats().getPowerRecharge();
  app->PowerRechargedHandler();
  app->PowerRechargedHandler();
  NS_TEST_EXPECT_MSG_EQ(Stats().getPowerRecharge(), recharges + 1, "recharge counted once");

  app->m_state = RhpmanApp::State::STOPPED;
  Simulator::Destroy();
}

void ElectionFitnessFiniteWhenStable::DoRun(void) {
  Ptr<RhpmanApp> empty = CreateTestApp();
  Ptr<RhpmanApp> half = CreateTestApp();
  for (uint64_t i = 0; i < 5; i++) half->m_storage.StoreItem(Item(i + 1));

  NS_TEST_EXPECT_MSG_LT(empty->CalculateElectionFitness(), DBL_MAX, "fitness is finite");
  NS_TEST_EXPECT_MSG_GT(
      empty->CalculateElectionFitness(),
      half->CalculateElectionFitness(),
      "more free storage is fitter");

  Simulator::Destroy();
}

void ElectionTieBrokenByAddress::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  double fitness = app->CalculateElectionFitness();
  uint32_t address = app->m_address;

  app->m_peerFitness[address + 1] = fitness;
  NS_TEST_EXPECT_MSG_EQ(
      app->GetNewRole(),
      RhpmanApp::Role::REPLICATING,
      "tie with a higher address is won");

  app->m_peerFitness[address - 1] = fitness;
  NS_TEST_EXPECT_MSG_EQ(
      app->GetNewRole(),
      RhpmanApp::Role::NON_REPLICATING,
      "tie with a lower address is lost");

  // a peer that reported a marginally higher value earlier (energy drains) is still a tie
  app->m_peerFitness.clear();
  app->m_peerFitness[address + 1] = fitness * 1.0001;
  NS_TEST_EXPECT_MSG_EQ(
      app->GetNewRole(),
      RhpmanApp::Role::REPLICATING,
      "near tie with a higher address is won");

  app->m_peerFitness[address + 2] = fitness * 1.1;
  NS_TEST_EXPECT_MSG_EQ(
      app->GetNewRole(),
      RhpmanApp::Role::NON_REPLICATING,
      "a clearly fitter peer wins");

  Simulator::Destroy();
}

void NoElectionWhenReplicaKnown::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_replicating_nodes.insert(100);
  uint64_t elections = Stats().getSent(Stats::Type::ELECTION_REQUEST);

  app->TriggerElection();
  NS_TEST_EXPECT_MSG_EQ(
      Stats().getSent(Stats::Type::ELECTION_REQUEST),
      elections,
      "a replica holder is known");

  app->m_replicating_nodes.clear();
  app->TriggerElection();
  NS_TEST_EXPECT_MSG_EQ(
      Stats().getSent(Stats::Type::ELECTION_REQUEST),
      elections + 1,
      "no replica holder is known");

  Simulator::Destroy();
}

void NoElectionOnNonReplicaPeerTimeout::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_peerProfiles[100] = 0.5;
  app->m_peerFitness[100] = 1;
  uint64_t elections = Stats().getSent(Stats::Type::ELECTION_REQUEST);

  app->ProfileTimeout(100);

  NS_TEST_EXPECT_MSG_EQ(app->m_peerProfiles.count(100), 0, "peer removed");
  NS_TEST_EXPECT_MSG_EQ(
      Stats().getSent(Stats::Type::ELECTION_REQUEST),
      elections,
      "peer was not a replica holder");

  Simulator::Destroy();
}

void NoElectionOnStepDownAnnouncement::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_replicating_nodes.insert(100);
  uint64_t elections = Stats().getSent(Stats::Type::ELECTION_REQUEST);

  app->HandleModeChange(100, 0);

  NS_TEST_EXPECT_MSG_EQ(app->m_replicating_nodes.count(100), 0, "replica holder removed");
  NS_TEST_EXPECT_MSG_EQ(
      Stats().getSent(Stats::Type::ELECTION_REQUEST),
      elections,
      "the watchdog starts the election, not the announcement");

  app->HandleModeChange(100, 200);
  NS_TEST_EXPECT_MSG_EQ(app->m_replicating_nodes.count(200), 1, "handover target added");

  Simulator::Destroy();
}

void CarryAtCarryingThreshold::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_wcol = 0.5;
  app->m_wcdc = 0.5;
  app->m_carryingThreshold = 0.5;
  app->m_replicating_nodes.insert(100);
  app->m_zone.insert(100);  // U_col = 1, U_cdc = 0 -> P = 0.5

  app->HandleStore(200, Item(1), RhpmanApp::GenerateStore(Item(1)));

  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.Count(), 1, "P >= tau so the item is carried");

  Simulator::Destroy();
}

void LookupUsesRequestSigma::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_peerProfiles[100] = 0.3;
  app->m_zone.insert(100);
  uint64_t lookups = Stats().getSent(Stats::Type::LOOKUP);

  // this node has P = 0, the requestor has P = 0.5 so the peer with 0.3 must not be asked
  app->HandleLookup(200, 1000, 1, 0.5);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::LOOKUP), lookups, "peer below sigma");

  app->HandleLookup(200, 1001, 1, 0.2);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::LOOKUP), lookups + 1, "peer above sigma");

  Simulator::Destroy();
}

void ColocationRequiresReplicaInZone::DoRun(void) {
  RhpmanApp rhpman;
  rhpman.m_replicating_nodes.insert(100);

  NS_TEST_EXPECT_MSG_EQ_TOL(rhpman.CalculateColocation(), 0, 0.00001, "replica is too far away");

  rhpman.m_zone.insert(100);
  NS_TEST_EXPECT_MSG_EQ_TOL(rhpman.CalculateColocation(), 1, 0.00001, "replica is in the zone");
}

void LookupOnlyToReplicasInZone::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_replicating_nodes.insert(100);
  app->m_replicating_nodes.insert(101);
  app->m_zone.insert(101);
  uint64_t lookups = Stats().getSent(Stats::Type::LOOKUP);

  app->RunProbabilisticLookup(1000, 1, app->m_address, 0);

  NS_TEST_EXPECT_MSG_EQ(
      Stats().getSent(Stats::Type::LOOKUP),
      lookups + 1,
      "only the replica holder in the zone is asked");

  Simulator::Destroy();
}

void TableWithoutHistory::DoRun(void) {
  Table table(0, 2);
  table.UpdateTable("DSDV\n");

  NS_TEST_EXPECT_MSG_EQ(table.ComputeChangeDegree(), 0, "nothing stored");
  NS_TEST_EXPECT_MSG_EQ(table.GetCurrentNeighbors().size(), 0, "nothing stored");
}

void PeerTableSizedForProfileDelay::DoRun(void) {
  RhpmanApp rhpman;

  rhpman.m_profileDelay = Seconds(6);
  rhpman.SetupPeerTable();
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_table_refresh_interval, Seconds(1), "sampled every second");
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_peerTable.numTables, 7, "oldest sample is 6s old");

  rhpman.m_profileDelay = Seconds(0.5);
  rhpman.SetupPeerTable();
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_table_refresh_interval, Seconds(0.5), "sampled every T");
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_peerTable.numTables, 2, "oldest sample is 0.5s old");

  rhpman.m_profileDelay = Seconds(2.5);
  rhpman.SetupPeerTable();
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_table_refresh_interval, Seconds(2.5 / 3), "evenly divides T");
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_peerTable.numTables, 4, "oldest sample is 2.5s old");
}

void StopTwiceCountsPendingOnce::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_state = RhpmanApp::State::RUNNING;
  app->m_pendingLookups.insert(1);
  uint64_t pending = Stats().getPending();

  app->StopApplication();
  app->StopApplication();

  NS_TEST_EXPECT_MSG_EQ(Stats().getPending(), pending + 1, "pending lookup counted once");

  Simulator::Destroy();
}

void SaveBeforeStartKeepsItem::DoRun(void) {
  RhpmanApp rhpman;
  rhpman.m_storageSpace = 10;

  NS_TEST_EXPECT_MSG_EQ(rhpman.Save(Item(1)), true, "item saved");
  NS_TEST_EXPECT_MSG_EQ(rhpman.m_storage.HasItem(1), true, "item is stored");
}

void ForwardedCountsAsTransmissionOnly::DoRun(void) {
  Stats stats;
  uint64_t total = stats.getTotalSent();
  uint64_t pings = stats.getSent(Stats::Type::PING);

  stats.addForwarded();

  NS_TEST_EXPECT_MSG_EQ(stats.getTotalSent(), total + 1, "counted as a transmission");
  NS_TEST_EXPECT_MSG_EQ(stats.getSent(Stats::Type::PING), pings, "not counted as a new ping");
}

// the version must survive being sent over the network
void DataItemVersionSerialized::DoRun(void) {
  Ptr<RhpmanApp> sender = CreateTestApp();
  Ptr<RhpmanApp> receiver = CreateTestApp();
  // put both nodes on the same channel and subnet
  Ptr<SimpleChannel> channel = CreateObject<SimpleChannel>();
  std::vector<Ptr<RhpmanApp>> apps = {sender, receiver};
  for (uint32_t i = 0; i < apps.size(); i++) {
    Ptr<Node> node = apps[i]->GetNode();
    DynamicCast<SimpleNetDevice>(node->GetDevice(0))->SetChannel(channel);
    Ptr<Ipv4> ipv4 = node->GetObject<Ipv4>();
    ipv4->RemoveAddress(1, 0);
    ipv4->AddAddress(1, Ipv4InterfaceAddress(Ipv4Address(0x0a090001 + i), "255.255.255.0"));
    apps[i]->m_address = apps[i]->GetID();
  }
  receiver->m_role = RhpmanApp::Role::REPLICATING;

  sender->SendMessage(
      Ipv4Address(receiver->m_address),
      RhpmanApp::GenerateStore(Item(1, 3)),
      Stats::Type::STORE);
  Simulator::Stop(Seconds(1));
  Simulator::Run();

  NS_TEST_ASSERT_MSG_EQ(receiver->m_storage.HasItem(1), true, "the item was received");
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(receiver, 1), 3, "the version is part of the message");

  Simulator::Destroy();
}

void ReplicaKeepsNewestVersion::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_role = RhpmanApp::Role::REPLICATING;

  app->HandleStore(200, Item(1, 0), RhpmanApp::GenerateStore(Item(1, 0)));
  app->HandleStore(200, Item(1, 1), RhpmanApp::GenerateStore(Item(1, 1)));
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 1, "newer version replaces the stored one");

  app->HandleStore(200, Item(1, 0), RhpmanApp::GenerateStore(Item(1, 0)));
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 1, "an older version is ignored");

  std::vector<std::shared_ptr<DataItem>> items = {Item(1, 1), Item(1, 2)};
  NS_TEST_EXPECT_MSG_EQ(app->HandleTransfer(items, false), 1, "only the newer item is taken");
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 2, "transferred update is applied");

  Simulator::Destroy();
}

void ReplicaBuffersOutOfOrderUpdates::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_role = RhpmanApp::Role::REPLICATING;
  app->m_outOfOrderTimeout = Seconds(0);

  app->StoreReplica(Item(1, 0));
  app->StoreReplica(Item(1, 3));
  app->StoreReplica(Item(1, 2));
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 0, "versions 2 and 3 wait for version 1");
  NS_TEST_EXPECT_MSG_EQ(app->GetKnownVersion(1), 3, "held updates are known");

  app->StoreReplica(Item(1, 1));
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 3, "the gap is filled, all updates applied");
  NS_TEST_EXPECT_MSG_EQ(app->m_outOfOrder.size(), 0, "nothing is held anymore");

  Simulator::Destroy();
}

void OutOfOrderGapSkippedWhenFull::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_role = RhpmanApp::Role::REPLICATING;
  app->m_outOfOrderTimeout = Seconds(0);
  app->m_outOfOrderBufferSize = 1;

  app->StoreReplica(Item(1, 0));
  app->StoreReplica(Item(1, 2));
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 0, "version 2 waits");

  app->StoreReplica(Item(1, 3));
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 3, "buffer overflowed, the gap is skipped");
  NS_TEST_EXPECT_MSG_EQ(app->m_outOfOrder.size(), 0, "nothing is held anymore");

  Simulator::Destroy();
}

void OutOfOrderGapSkippedAfterTimeout::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_role = RhpmanApp::Role::REPLICATING;
  app->m_outOfOrderTimeout = Seconds(10);

  app->StoreReplica(Item(1, 0));
  app->StoreReplica(Item(1, 2));

  Simulator::Stop(Seconds(5));
  Simulator::Run();
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 0, "still waiting for version 1");

  Simulator::Stop(Seconds(6));
  Simulator::Run();
  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 2, "gave up on version 1");

  Simulator::Destroy();
}

void CarrierKeepsNewestVersion::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_carryingThreshold = 0;
  app->m_peerProfiles[100] = 1;
  app->m_zone.insert(100);
  uint64_t stores = Stats().getSent(Stats::Type::STORE);

  app->HandleStore(200, Item(1, 0), RhpmanApp::GenerateStore(Item(1, 0)));
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::STORE), stores + 1, "forwarded");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.GetItem(1)->getVersion(), 0, "carried");

  // the same data is only forwarded once, even if it is not in the storage
  app->HandleStore(300, Item(1, 0), RhpmanApp::GenerateStore(Item(1, 0)));
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::STORE), stores + 1, "not forwarded again");

  app->m_bufferDelivered[1].insert(400);
  app->HandleStore(200, Item(1, 1), RhpmanApp::GenerateStore(Item(1, 1)));
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::STORE), stores + 2, "update forwarded");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.GetItem(1)->getVersion(), 1, "update carried");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.Count(), 1, "the old version was replaced");
  NS_TEST_EXPECT_MSG_EQ(app->m_bufferDelivered[1].count(400), 0, "update not delivered yet");

  app->HandleStore(200, Item(1, 0), RhpmanApp::GenerateStore(Item(1, 0)));
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::STORE), stores + 2, "old version dropped");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.GetItem(1)->getVersion(), 1, "still the update");

  Simulator::Destroy();
}

void OwnerUpdateIsDisseminated::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_state = RhpmanApp::State::RUNNING;
  app->m_peerProfiles[100] = 1;
  app->m_zone.insert(100);
  app->m_storage.StoreItem(Item(1, 0));
  uint64_t stores = Stats().getSent(Stats::Type::STORE);
  uint64_t updates = Stats().getUpdate();

  app->Update(Item(1, 1));

  NS_TEST_EXPECT_MSG_EQ(StoredVersion(app, 1), 1, "the owner keeps the new version");
  NS_TEST_EXPECT_MSG_EQ(app->m_storage.Count(), 1, "the old version was replaced");
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::STORE), stores + 1, "update sent");
  NS_TEST_EXPECT_MSG_EQ(Stats().getUpdate(), updates + 1, "update counted");

  app->m_state = RhpmanApp::State::STOPPED;
  Simulator::Destroy();
}

void StaleLookupCounted::DoRun(void) {
  RhpmanApp rhpman;
  uint64_t success = Stats().getSuccess();
  uint64_t stale = Stats().getStale();

  rhpman.SuccessfulLookup(Item(1, 2));
  NS_TEST_EXPECT_MSG_EQ(Stats().getStale(), stale, "first access is never stale");

  rhpman.SuccessfulLookup(Item(1, 1));
  NS_TEST_EXPECT_MSG_EQ(Stats().getStale(), stale + 1, "older than the last access");

  rhpman.SuccessfulLookup(Item(1, 2));
  rhpman.SuccessfulLookup(Item(2, 0));
  NS_TEST_EXPECT_MSG_EQ(Stats().getStale(), stale + 1, "same version or other item is not stale");
  NS_TEST_EXPECT_MSG_EQ(Stats().getSuccess(), success + 4, "stale lookups are still successes");
}

void CarrierIgnoresHolderOutsideZone::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_buffer.StoreItem(Item(1));
  uint64_t transfers = Stats().getSent(Stats::Type::TRANSFER);

  app->HandlePing(100, 1, 1, true);

  NS_TEST_EXPECT_MSG_EQ(app->m_replicating_nodes.count(100), 1, "replica holder is remembered");
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers, "holder is not in h");

  Simulator::Destroy();
}

void CarrierEmptyTransferOnlyOnFirstContact::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_zone.insert(100);
  app->m_zone.insert(101);
  uint64_t transfers = Stats().getSent(Stats::Type::TRANSFER);

  app->HandlePing(100, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 1, "first contact");

  app->HandlePing(100, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 1, "already met");

  app->m_optionalNoEmptyTransfers = true;
  app->HandlePing(101, 1, 1, true);
  NS_TEST_EXPECT_MSG_EQ(Stats().getSent(Stats::Type::TRANSFER), transfers + 1, "never empty");

  Simulator::Destroy();
}

void CarrierBufferFcfs::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_buffer.Init(2);

  app->CarryItem(Item(1));
  app->m_bufferDelivered[1].insert(100);
  app->CarryItem(Item(2));
  NS_TEST_EXPECT_MSG_EQ(app->CarryItem(Item(3)), true, "a new item is not rejected");

  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.Count(), 2, "buffer is full");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.HasItem(1), false, "the first item was dropped");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.HasItem(3), true, "the new item is carried");
  NS_TEST_EXPECT_MSG_EQ(app->m_bufferDelivered.count(1), 0, "delivery state was dropped");

  // a newer version of a carried item replaces it without dropping another item
  app->CarryItem(Item(2, 1));
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.HasItem(3), true, "nothing dropped for an update");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.GetOldestID(), 3, "the update counts as a new arrival");

  Simulator::Destroy();
}

void ReplicaIgnoresElectionRequest::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_state = RhpmanApp::State::RUNNING;
  app->m_role = RhpmanApp::Role::REPLICATING;

  app->HandleElectionRequest();
  NS_TEST_EXPECT_MSG_EQ(app->m_election_results_event.IsPending(), false, "holder does not run");

  app->m_role = RhpmanApp::Role::NON_REPLICATING;
  app->HandleElectionRequest();
  NS_TEST_EXPECT_MSG_EQ(app->m_election_results_event.IsPending(), true, "client runs");

  app->m_state = RhpmanApp::State::STOPPED;
  Simulator::Destroy();
}

void ReplicaNotDemotedByElection::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_role = RhpmanApp::Role::REPLICATING;
  app->m_peerFitness[app->m_address + 1] = app->CalculateElectionFitness() * 10;
  uint64_t stepDowns = Stats().getStepDown();

  app->CheckElectionResults();

  NS_TEST_EXPECT_MSG_EQ(app->GetRole(), RhpmanApp::Role::REPLICATING, "still a replica holder");
  NS_TEST_EXPECT_MSG_EQ(Stats().getStepDown(), stepDowns, "no step down");

  Simulator::Destroy();
}

void KnownReplicaBlocksStepUp::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_peerFitness[app->m_address + 1] = app->CalculateElectionFitness() / 10;
  NS_TEST_EXPECT_MSG_EQ(app->GetNewRole(), RhpmanApp::Role::REPLICATING, "fittest node wins");

  // replica holders are spaced at least h_r hops apart (paper 4.2), with a holder in the
  // neighborhood even the fittest node stays a client, whatever the holder's own fitness is
  app->m_replicating_nodes.insert(app->m_address + 2);
  NS_TEST_EXPECT_MSG_EQ(app->GetNewRole(), RhpmanApp::Role::NON_REPLICATING, "holder is known");

  app->m_replicating_nodes.clear();
  app->CheckElectionResults();
  NS_TEST_EXPECT_MSG_EQ(app->GetRole(), RhpmanApp::Role::REPLICATING, "steps up without holder");

  Simulator::Destroy();
}

void LowBatteryNotElected::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  NS_TEST_EXPECT_MSG_EQ(app->GetNewRole(), RhpmanApp::Role::REPLICATING, "alone, so it wins");

  // above any possible energy level, it would step down again at the next exit check
  app->m_low_power_threshold = 2;
  NS_TEST_EXPECT_MSG_EQ(app->GetNewRole(), RhpmanApp::Role::NON_REPLICATING, "low battery");

  Simulator::Destroy();
}

void LowBatteryRefusesHandover::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_low_power_threshold = 2;
  uint64_t stepUps = Stats().getStepUp();

  uint32_t kept = app->HandleTransfer({Item(1), Item(2)}, true);

  NS_TEST_EXPECT_MSG_EQ(app->GetRole(), RhpmanApp::Role::NON_REPLICATING, "did not step up");
  NS_TEST_EXPECT_MSG_EQ(Stats().getStepUp(), stepUps, "no step up counted");
  NS_TEST_EXPECT_MSG_EQ(kept, 2, "both items are kept");
  NS_TEST_EXPECT_MSG_EQ(app->m_buffer.Count(), 2, "items are carried in the buffer");

  Simulator::Destroy();
}

void IsolatedNodeNotFittest::DoRun(void) {
  Ptr<RhpmanApp> app = CreateTestApp();
  app->m_profileDelay = Seconds(1);
  app->SetupPeerTable();
  double capacity = app->GetWeightedStorageSpace() + app->GetWeightedEnergyLevel();

  // no neighbors in n(t - T) or n(t), U_cdc is 0 / 0
  NS_TEST_EXPECT_MSG_EQ(app->m_peerTable.HadNeighbors(), false, "no neighbors");
  NS_TEST_EXPECT_MSG_EQ_TOL(app->CalculateElectionFitness(), capacity, 1e-9, "M = 1");

  // the same neighbor T seconds ago and now, a stable neighborhood is fitter than any mobile one
  app->m_peerTable.nextTable();
  app->m_peerTable.tables[app->m_peerTable.lastTable] = {100};
  app->m_peerTable.tables[app->m_peerTable.currentTable] = {100};
  NS_TEST_EXPECT_MSG_EQ(app->m_peerTable.ComputeChangeDegree(), 0, "nothing changed");
  NS_TEST_EXPECT_MSG_GT(app->CalculateElectionFitness(), capacity * 1000, "stable node wins");

  // every neighbor changed, as mobile as a node without neighbors
  app->m_peerTable.tables[app->m_peerTable.currentTable] = {200};
  NS_TEST_EXPECT_MSG_EQ_TOL(app->CalculateElectionFitness(), capacity, 1e-9, "M = 1");

  Simulator::Destroy();
}
