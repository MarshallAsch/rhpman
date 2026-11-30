#ifndef __RHPMAN_PARAMS_TEST_H
#define __RHPMAN_PARAMS_TEST_H

// An essential include is test.h
#include "ns3/test.h"

using namespace ns3;

/// --radioModel accepts disk, ns3 and realistic and rejects anything else.
class RadioModelParamValidation : public TestCase {
 public:
  RadioModelParamValidation();

 private:
  virtual void DoRun(void);
};

/// --mobilityModel accepts the known models and rejects anything else; only
/// the community model needs enough nodes to fill the partitions.
class MobilityModelParamValidation : public TestCase {
 public:
  MobilityModelParamValidation();

 private:
  virtual void DoRun(void);
};

/// --mobilityModel=trace needs a readable ns-2 trace with every node in it.
class MobilityTraceParamValidation : public TestCase {
 public:
  MobilityTraceParamValidation();

 private:
  virtual void DoRun(void);
};

#endif
