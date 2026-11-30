/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */

// Include a header file from your module to test.
#include "ns3/rhpman.h"

// An essential include is test.h
#include "ns3/test.h"

#include "algorithm-tests.h"
#include "dataItem-tests.h"
#include "params-tests.h"
#include "phone-tests.h"
#include "rhpman-tests.h"
#include "stats-tests.h"
#include "storage-tests.h"
#include "table-tests.h"

// Do not put your test classes in namespace ns3.  You may find it useful
// to use the using directive to access the ns3 namespace directly
using namespace ns3;

// The TestSuite class names the TestSuite, identifies what type of TestSuite,
// and enables the TestCases to be run.  Typically, only the constructor for
// this class must be defined
//
class RhpmanTestSuite : public TestSuite {
 public:
  RhpmanTestSuite();
};

RhpmanTestSuite::RhpmanTestSuite() : TestSuite("rhpman", Type::UNIT) {
  // TestDuration for TestCase can be QUICK, EXTENSIVE or TAKES_FOREVER

  // storage tests
  AddTestCase(new DefaultStorage, TestCase::Duration::QUICK);
  AddTestCase(new StorageCapacityOne, TestCase::Duration::QUICK);
  AddTestCase(new StorageCapacityChange, TestCase::Duration::QUICK);
  AddTestCase(new RemoveStoredItem, TestCase::Duration::QUICK);
  AddTestCase(new RemoveNonExistantItem, TestCase::Duration::QUICK);
  AddTestCase(new ClearStorage, TestCase::Duration::QUICK);

  AddTestCase(new StoragePercentUsedEmpty, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentUsedHalf, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentUsedMost, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentUsedFull, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentFreeEmpty, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentFreeHalf, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentFreeMost, TestCase::Duration::QUICK);
  AddTestCase(new StoragePercentFreeFull, TestCase::Duration::QUICK);

  // data item tests
  AddTestCase(new DataItemDefault, TestCase::Duration::QUICK);
  AddTestCase(new DataItemNoID, TestCase::Duration::QUICK);
  AddTestCase(new DataItemString, TestCase::Duration::QUICK);

  // table tests
  AddTestCase(new DefaultTableChangeDegree, TestCase::Duration::QUICK);
  AddTestCase(new EmptyTableChangeDegree, TestCase::Duration::QUICK);
  AddTestCase(new OneTableChangeDegree, TestCase::Duration::QUICK);
  AddTestCase(new SameTableChangeDegree, TestCase::Duration::QUICK);
  AddTestCase(new ChangeDegreeNodeLeaving, TestCase::Duration::QUICK);
  AddTestCase(new ChangeDegreeNodeJoining, TestCase::Duration::QUICK);
  AddTestCase(new ChangeDegreeNodeJoiningMultiple, TestCase::Duration::QUICK);
  AddTestCase(new ChangeDegreeNodeJoinLeaveIntermediate, TestCase::Duration::QUICK);
  AddTestCase(new ChangeDegreeStartUpBehaviour, TestCase::Duration::QUICK);

  AddTestCase(new GetNeighboursEmpty, TestCase::Duration::QUICK);
  AddTestCase(new GetNeighborsDSDVFilterLocal, TestCase::Duration::QUICK);
  AddTestCase(new GetNeighborsDSDVFilter2Hops, TestCase::Duration::QUICK);
  AddTestCase(new GetNeighborsDSDVFilter0Hops, TestCase::Duration::QUICK);

  AddTestCase(new GetNeighborsAODVFilterLocal, TestCase::Duration::QUICK);
  AddTestCase(new GetNeighborsAODVFilterUpOnly, TestCase::Duration::QUICK);
  AddTestCase(new GetNeighborsAODVFilter3Hops, TestCase::Duration::QUICK);
  AddTestCase(new GetNeighborsAODVFilter2Hops, TestCase::Duration::QUICK);

  // rhpman app tests
  AddTestCase(new InitalRoleNonReplicating, TestCase::Duration::QUICK);

  // free space checks
  AddTestCase(new GetFreeSpaceEmpty, TestCase::Duration::QUICK);
  AddTestCase(new GetFreeSpaceFull, TestCase::Duration::QUICK);
  AddTestCase(new GetFreeSpaceHalf, TestCase::Duration::QUICK);

  // colocation
  AddTestCase(new ColocationIfReplicating, TestCase::Duration::QUICK);
  AddTestCase(new ColocationIfNonReplicatingNoKnownReplicators, TestCase::Duration::QUICK);
  AddTestCase(new ColocationIfNonReplicatingOneKnownReplicators, TestCase::Duration::QUICK);
  AddTestCase(new ColocationIfNonReplicatingMultipleKnownReplicators, TestCase::Duration::QUICK);

  // change degree
  AddTestCase(new InitalChangeDegree, TestCase::Duration::QUICK);

  // node profile
  AddTestCase(new ProfileIfReplicatingNode, TestCase::Duration::QUICK);
  AddTestCase(new ProfileIfNonReplicatingNodeEmptyTable, TestCase::Duration::QUICK);
  AddTestCase(new ProfileIfNonReplicatingNodeKnowsOtherNodes, TestCase::Duration::QUICK);
  AddTestCase(
      new ProfileIfNonReplicatingNodeKnowsOtherNodesDifferentWeight,
      TestCase::Duration::QUICK);

  // storage wight
  AddTestCase(new WeightedStorageSpaceEmpty, TestCase::Duration::QUICK);
  AddTestCase(new WeightedStorageSpaceFull, TestCase::Duration::QUICK);
  AddTestCase(new WeightedStorageSpaceHalf, TestCase::Duration::QUICK);
  AddTestCase(new WeightedStorageSpaceHalfSmallWeight, TestCase::Duration::QUICK);

  // callback calling
  AddTestCase(new SuccessLookupNullCallback, TestCase::Duration::QUICK);
  AddTestCase(new SuccessLookupNonNullCallback, TestCase::Duration::QUICK);
  AddTestCase(new FailedLookupNullCallback, TestCase::Duration::QUICK);
  AddTestCase(new FailedLookupNonNullCallback, TestCase::Duration::QUICK);

  // id generator
  AddTestCase(new GenerateIdTest, TestCase::Duration::QUICK);

  // address filtering
  AddTestCase(new FilterAddressSingleNoAddresses, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressSingleNotInSet, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressSingleInSet, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressMultipleNoAddressesNoExclude, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressMultipleNoAddressesExclude, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressMultipleAddressesNoExclude, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressMultipleAddressesSingleExclude, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressMultipleAddressesSingleExcludeNotInSet, TestCase::Duration::QUICK);
  AddTestCase(new FilterAddressMultipleAddressesSingleExcludeInSetMix, TestCase::Duration::QUICK);

  // callback registering
  AddTestCase(new RegisterSuccessCallback, TestCase::Duration::QUICK);
  AddTestCase(new RegisterSuccessCallbackNull, TestCase::Duration::QUICK);
  AddTestCase(new RegisterFailureCallback, TestCase::Duration::QUICK);
  AddTestCase(new RegisterFailureCallbackNull, TestCase::Duration::QUICK);

  // stats tests
  AddTestCase(new StatsTestResetCounters, TestCase::Duration::QUICK);
  AddTestCase(new TypeStringValidValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsPrintDefaultPrefix, TestCase::Duration::QUICK);
  AddTestCase(new StatsPrintWithPrefix, TestCase::Duration::QUICK);

  // stats inital value checks
  AddTestCase(new InitalSaveValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalLookupValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalSuccessValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalFailedValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalLateValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalTotalPendingValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalTotalSentValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalTotalReceivedValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalTotalExpectedReceiveValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalDuplicateValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalStepUpValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalStepDownValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalCacheHitValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalPowerLossValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalPowerRechargedValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalSentTypeValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalReceivedTypeValue, TestCase::Duration::QUICK);
  AddTestCase(new InitalExpectedTypeValue, TestCase::Duration::QUICK);

  // stats increment once
  AddTestCase(new StatsIncrementSaveOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementLookupOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSuccessOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementFailedOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementLateOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementCacheHitOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementPowerLossOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementPowerRechargedOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementDuplicateMessageOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementElectionStepUpOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementElectionStepDownOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsAddPendingOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentUnknownOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentPingOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentModeChangeOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentElectionRequestOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentStoreOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupResponseOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentTransferOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentUnknownMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentPingMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentModeChangeMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentElectionRequestMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentStoreMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupResponseMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentTransferMultipleOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedUnknownOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedPingOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedModeChangeOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedElectionRequestOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedStoreOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedLookupnOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedLookupResponseOnlyOnce, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedTransferOnlyOnce, TestCase::Duration::QUICK);

  // stats increment multiple times
  AddTestCase(new StatsIncrementSaveMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementLookupMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSuccessMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementFailedMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementLateMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementCacheHitMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementPowerLossMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementPowerRechargedMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementDuplicateMessageMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementElectionStepUpMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementElectionStepDownMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsAddPendingMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentUnknownMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentPingMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentModeChangeMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentElectionRequestMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentStoreMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupResponseMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentTransferMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentUnknownMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentPingMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentModeChangeMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(
      new StatsIncrementSentElectionRequestMultipleMultipleTimes,
      TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentStoreMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupResponseMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentTransferMultipleMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedUnknownMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedPingMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedModeChangeMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedElectionRequestMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedStoreMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedLookupnMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedLookupResponseMultipleTimes, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedTransferMultipleTimes, TestCase::Duration::QUICK);

  // stats increment should affect the same counts from multiple instances
  AddTestCase(new StatsIncrementSaveStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementLookupStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSuccessStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementFailedStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementLateStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementCacheHitStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementPowerLossStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementPowerRechargedStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementDuplicateMessageStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementElectionStepUpStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementElectionStepDownStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsAddPendingStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentUnknownStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentPingStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentModeChangeStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentElectionRequestStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentStoreStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupResponseStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentTransferStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentUnknownMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentPingMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentModeChangeMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentElectionRequestMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentStoreMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentLookupResponseMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementSentTransferMultipleStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedUnknownStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedPingStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedModeChangeStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedElectionRequestStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedStoreStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedLookupnStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedLookupResponseStaticValues, TestCase::Duration::QUICK);
  AddTestCase(new StatsIncrementReceivedTransferStaticValues, TestCase::Duration::QUICK);

  AddTestCase(new StatsQueryDelayDefault, TestCase::Duration::QUICK);
  AddTestCase(new StatsQueryDelayOne, TestCase::Duration::QUICK);
  AddTestCase(new StatsQueryDelayHigher, TestCase::Duration::QUICK);
  AddTestCase(new StatsQueryDelayLower, TestCase::Duration::QUICK);
  AddTestCase(new StatsQueryDelayMultiple, TestCase::Duration::QUICK);

  // protocol / algorithm regression tests
  AddTestCase(new FloodedPingReachesNeighborhood, TestCase::Duration::QUICK);
  AddTestCase(new CarrierDeliversEachItemOncePerHolder, TestCase::Duration::QUICK);
  AddTestCase(new PingNonReplicatingRemovesReplica, TestCase::Duration::QUICK);
  AddTestCase(new PingFromReplicaRearmsWatchdog, TestCase::Duration::QUICK);
  AddTestCase(new TransferStepUpStoresInStorage, TestCase::Duration::QUICK);
  AddTestCase(new NextBestReplicaNoCandidate, TestCase::Duration::QUICK);
  AddTestCase(new StepDownWithoutCandidateSendsNoTransfer, TestCase::Duration::QUICK);
  AddTestCase(new PowerLossHandledOnce, TestCase::Duration::QUICK);
  AddTestCase(new ElectionFitnessFiniteWhenStable, TestCase::Duration::QUICK);
  AddTestCase(new ElectionTieBrokenByAddress, TestCase::Duration::QUICK);
  AddTestCase(new NoElectionWhenReplicaKnown, TestCase::Duration::QUICK);
  AddTestCase(new NoElectionOnNonReplicaPeerTimeout, TestCase::Duration::QUICK);
  AddTestCase(new NoElectionOnStepDownAnnouncement, TestCase::Duration::QUICK);
  AddTestCase(new CarryAtCarryingThreshold, TestCase::Duration::QUICK);
  AddTestCase(new LookupUsesRequestSigma, TestCase::Duration::QUICK);
  AddTestCase(new ColocationRequiresReplicaInZone, TestCase::Duration::QUICK);
  AddTestCase(new LookupOnlyToReplicasInZone, TestCase::Duration::QUICK);
  AddTestCase(new TableWithoutHistory, TestCase::Duration::QUICK);
  AddTestCase(new PeerTableSizedForProfileDelay, TestCase::Duration::QUICK);
  AddTestCase(new StopTwiceCountsPendingOnce, TestCase::Duration::QUICK);
  AddTestCase(new SaveBeforeStartKeepsItem, TestCase::Duration::QUICK);
  AddTestCase(new ForwardedCountsAsTransmissionOnly, TestCase::Duration::QUICK);
  AddTestCase(new DataItemVersionSerialized, TestCase::Duration::QUICK);
  AddTestCase(new ReplicaKeepsNewestVersion, TestCase::Duration::QUICK);
  AddTestCase(new ReplicaBuffersOutOfOrderUpdates, TestCase::Duration::QUICK);
  AddTestCase(new OutOfOrderGapSkippedWhenFull, TestCase::Duration::QUICK);
  AddTestCase(new OutOfOrderGapSkippedAfterTimeout, TestCase::Duration::QUICK);
  AddTestCase(new CarrierKeepsNewestVersion, TestCase::Duration::QUICK);
  AddTestCase(new OwnerUpdateIsDisseminated, TestCase::Duration::QUICK);
  AddTestCase(new StaleLookupCounted, TestCase::Duration::QUICK);
  AddTestCase(new CarrierIgnoresHolderOutsideZone, TestCase::Duration::QUICK);
  AddTestCase(new CarrierEmptyTransferOnlyOnFirstContact, TestCase::Duration::QUICK);
  AddTestCase(new CarrierBufferFcfs, TestCase::Duration::QUICK);
  AddTestCase(new ReplicaIgnoresElectionRequest, TestCase::Duration::QUICK);
  AddTestCase(new ReplicaNotDemotedByElection, TestCase::Duration::QUICK);
  AddTestCase(new KnownReplicaBlocksStepUp, TestCase::Duration::QUICK);
  AddTestCase(new IsolatedNodeNotFittest, TestCase::Duration::QUICK);
  AddTestCase(new LowBatteryNotElected, TestCase::Duration::QUICK);
  AddTestCase(new LowBatteryRefusesHandover, TestCase::Duration::QUICK);

  // simulation parameter validation
  AddTestCase(new RadioModelParamValidation, TestCase::Duration::QUICK);
  AddTestCase(new MobilityModelParamValidation, TestCase::Duration::QUICK);
  AddTestCase(new MobilityTraceParamValidation, TestCase::Duration::QUICK);

  // body shadowing, phone energy model and charging
  AddTestCase(new BodyLossShape, TestCase::Duration::QUICK);
  AddTestCase(new BodyLossLink, TestCase::Duration::QUICK);
  AddTestCase(new BodyLossStationaryKeepsHeading, TestCase::Duration::QUICK);
  AddTestCase(new BodyLossParamValidation, TestCase::Duration::QUICK);
  AddTestCase(new DeviceProfilesShippedFile, TestCase::Duration::QUICK);
  AddTestCase(new DeviceProfilesRejectBadValues, TestCase::Duration::QUICK);
  AddTestCase(new InitialChargeDistribution, TestCase::Duration::QUICK);
  AddTestCase(new StateOfHealthScalesCapacity, TestCase::Duration::QUICK);
  AddTestCase(new EnergyModelParamValidation, TestCase::Duration::QUICK);
  AddTestCase(new NoEnergyModelReportsFull, TestCase::Duration::QUICK);
  AddTestCase(new HomeMobilityGoHomeAndResume, TestCase::Duration::QUICK);
  AddTestCase(new PhoneChargesAtHome, TestCase::Duration::QUICK);
}

// Do not forget to allocate an instance of this TestSuite
static RhpmanTestSuite rhpmanTestSuite;
