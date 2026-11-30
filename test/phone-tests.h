#ifndef __RHPMAN_PHONE_TEST_H
#define __RHPMAN_PHONE_TEST_H

#include "ns3/test.h"

using namespace ns3;

#define RHPMAN_TEST_CASE(Name)                                                                     \
  class Name : public TestCase {                                                                   \
   public:                                                                                         \
    Name();                                                                                        \
                                                                                                   \
   private:                                                                                        \
    void DoRun() override;                                                                         \
  };

/// body loss: 0 on the exposed side, MaxLoss when the body is in between, raised cosine shape
RHPMAN_TEST_CASE(BodyLossShape)
/// body loss of a link is the sum of both ends and the same in both directions
RHPMAN_TEST_CASE(BodyLossLink)
/// a node that stops keeps the heading it had while moving
RHPMAN_TEST_CASE(BodyLossStationaryKeepsHeading)
/// --bodyLoss is validated and only allowed with the realistic radio
RHPMAN_TEST_CASE(BodyLossParamValidation)
/// the shipped device profile file parses with the documented defaults
RHPMAN_TEST_CASE(DeviceProfilesShippedFile)
/// bad device profile files are rejected with a message naming the field
RHPMAN_TEST_CASE(DeviceProfilesRejectBadValues)
/// initial charges stay in their bands and the high band gets its share
RHPMAN_TEST_CASE(InitialChargeDistribution)
/// state of health scales the capacities and resistance, the battery starts at its initial charge
RHPMAN_TEST_CASE(StateOfHealthScalesCapacity)
/// --energyModel is validated, phone needs a valid profile file
RHPMAN_TEST_CASE(EnergyModelParamValidation)
/// a node without an energy source reports full energy and is never low on battery
RHPMAN_TEST_CASE(NoEnergyModelReportsFull)
/// the mobility wrapper walks home, stays there and resumes from home
RHPMAN_TEST_CASE(HomeMobilityGoHomeAndResume)
/// a phone below its go home level walks home, charges standing still, then moves on
RHPMAN_TEST_CASE(PhoneChargesAtHome)

#undef RHPMAN_TEST_CASE

#endif
