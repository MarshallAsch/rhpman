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
/// the mobility wrapper walks home, stays there and resumes from home
RHPMAN_TEST_CASE(HomeMobilityGoHomeAndResume)

#undef RHPMAN_TEST_CASE

#endif
