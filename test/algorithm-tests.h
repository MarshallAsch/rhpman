/// \file algorithm-tests.h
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
#ifndef __RHPMAN_ALGORITHM_TEST_H
#define __RHPMAN_ALGORITHM_TEST_H

#include "ns3/test.h"

using namespace ns3;

#define RHPMAN_ALGORITHM_TEST(name)                                                                \
  class name : public TestCase {                                                                   \
   public:                                                                                         \
    name();                                                                                        \
                                                                                                   \
   private:                                                                                        \
    virtual void DoRun(void);                                                                      \
  }

RHPMAN_ALGORITHM_TEST(FloodedPingReachesNeighborhood);
RHPMAN_ALGORITHM_TEST(CarrierDeliversEachItemOncePerHolder);
RHPMAN_ALGORITHM_TEST(PingNonReplicatingRemovesReplica);
RHPMAN_ALGORITHM_TEST(PingFromReplicaRearmsWatchdog);
RHPMAN_ALGORITHM_TEST(TransferStepUpStoresInStorage);
RHPMAN_ALGORITHM_TEST(NextBestReplicaNoCandidate);
RHPMAN_ALGORITHM_TEST(StepDownWithoutCandidateSendsNoTransfer);
RHPMAN_ALGORITHM_TEST(PowerLossHandledOnce);
RHPMAN_ALGORITHM_TEST(ElectionFitnessFiniteWhenStable);
RHPMAN_ALGORITHM_TEST(ElectionTieBrokenByAddress);
RHPMAN_ALGORITHM_TEST(NoElectionWhenReplicaKnown);
RHPMAN_ALGORITHM_TEST(NoElectionOnNonReplicaPeerTimeout);
RHPMAN_ALGORITHM_TEST(NoElectionOnStepDownAnnouncement);
RHPMAN_ALGORITHM_TEST(CarryAtCarryingThreshold);
RHPMAN_ALGORITHM_TEST(LookupUsesRequestSigma);
RHPMAN_ALGORITHM_TEST(ColocationRequiresReplicaInZone);
RHPMAN_ALGORITHM_TEST(LookupOnlyToReplicasInZone);
RHPMAN_ALGORITHM_TEST(TableWithoutHistory);
RHPMAN_ALGORITHM_TEST(PeerTableSizedForProfileDelay);
RHPMAN_ALGORITHM_TEST(StopTwiceCountsPendingOnce);
RHPMAN_ALGORITHM_TEST(SaveBeforeStartKeepsItem);
RHPMAN_ALGORITHM_TEST(ForwardedCountsAsTransmissionOnly);
RHPMAN_ALGORITHM_TEST(DataItemVersionSerialized);
RHPMAN_ALGORITHM_TEST(ReplicaKeepsNewestVersion);
RHPMAN_ALGORITHM_TEST(ReplicaBuffersOutOfOrderUpdates);
RHPMAN_ALGORITHM_TEST(OutOfOrderGapSkippedWhenFull);
RHPMAN_ALGORITHM_TEST(OutOfOrderGapSkippedAfterTimeout);
RHPMAN_ALGORITHM_TEST(CarrierKeepsNewestVersion);
RHPMAN_ALGORITHM_TEST(OwnerUpdateIsDisseminated);
RHPMAN_ALGORITHM_TEST(StaleLookupCounted);
RHPMAN_ALGORITHM_TEST(CarrierIgnoresHolderOutsideZone);
RHPMAN_ALGORITHM_TEST(CarrierEmptyTransferOnlyOnFirstContact);
RHPMAN_ALGORITHM_TEST(CarrierBufferFcfs);
RHPMAN_ALGORITHM_TEST(ReplicaIgnoresElectionRequest);
RHPMAN_ALGORITHM_TEST(ReplicaNotDemotedByElection);
RHPMAN_ALGORITHM_TEST(KnownReplicaBlocksStepUp);
RHPMAN_ALGORITHM_TEST(IsolatedNodeNotFittest);
RHPMAN_ALGORITHM_TEST(LowBatteryNotElected);
RHPMAN_ALGORITHM_TEST(LowBatteryRefusesHandover);

#undef RHPMAN_ALGORITHM_TEST

#endif
