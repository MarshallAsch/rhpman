#include "params-tests.h"

#include <string>
#include <vector>

#include "ns3/test.h"

#include "../examples/simulation-params.h"

using namespace rhpman;

namespace {

/// Runs SimulationParameters::parse on the given command line options.
std::pair<SimulationParameters, bool> Parse(std::vector<std::string> args) {
  args.insert(args.begin(), "rhpman-example");
  std::vector<char*> argv;
  for (auto& arg : args) {
    argv.push_back(arg.data());
  }
  argv.push_back(nullptr);
  return SimulationParameters::parse(static_cast<int>(args.size()), argv.data());
}

}  // namespace

RadioModelParamValidation::RadioModelParamValidation()
    : TestCase("--radioModel accepts disk, ns3 and realistic only") {}

void RadioModelParamValidation::DoRun() {
  auto [disk, diskOk] = Parse({});
  NS_TEST_ASSERT_MSG_EQ(diskOk, true, "default parameters must parse");
  NS_TEST_ASSERT_MSG_EQ(disk.radioModel, "disk", "disk is the default radio");
  NS_TEST_ASSERT_MSG_EQ(disk.nodeHeight, 0.0, "the paper radios keep nodes at z = 0");

  NS_TEST_ASSERT_MSG_EQ(Parse({"--radioModel=ns3"}).second, true, "ns3 is a radio model");

  auto [realistic, realisticOk] = Parse({"--radioModel=realistic"});
  NS_TEST_ASSERT_MSG_EQ(realisticOk, true, "realistic is a radio model");
  NS_TEST_ASSERT_MSG_EQ(realistic.nodeHeight, 1.5, "realistic radio puts antennas at 1.5 m");

  NS_TEST_ASSERT_MSG_EQ(Parse({"--radioModel=bogus"}).second, false, "unknown radio rejected");
}

MobilityModelParamValidation::MobilityModelParamValidation()
    : TestCase("--mobilityModel accepts the known models only") {}

void MobilityModelParamValidation::DoRun() {
  auto [community, ok] = Parse({});
  NS_TEST_ASSERT_MSG_EQ(ok, true, "default parameters must parse");
  NS_TEST_ASSERT_MSG_EQ(community.mobilityModel, "community", "community is the default");
  NS_TEST_ASSERT_MSG_EQ(community.travellerNodes, 32u, "160 nodes - 16 partitions x 8");

  auto [gm, gmOk] = Parse({"--mobilityModel=gauss-markov"});
  NS_TEST_ASSERT_MSG_EQ(gmOk, true, "gauss-markov is a mobility model");
  NS_TEST_ASSERT_MSG_EQ(gm.travellerNodes, 0u, "no travellers outside the community model");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--mobilityModel=steady-state-rwp"}).second,
      true,
      "steady-state-rwp is a mobility model");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--mobilityModel=bogus"}).second,
      false,
      "unknown mobility model rejected");

  // Too few nodes for 16 partitions of 8 only matters for the community model.
  NS_TEST_ASSERT_MSG_EQ(Parse({"--totalNodes=20"}).second, false, "partitions cannot be filled");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--totalNodes=20", "--mobilityModel=gauss-markov"}).second,
      true,
      "gauss-markov has no partitions");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--mobilityModel=steady-state-rwp", "--pbnVelocityMin=0"}).second,
      false,
      "steady-state-rwp needs a positive minimum speed");
}

MobilityTraceParamValidation::MobilityTraceParamValidation()
    : TestCase("--mobilityModel=trace validates the ns-2 trace file") {}

void MobilityTraceParamValidation::DoRun() {
  SetDataDir(NS_TEST_SOURCEDIR);
  std::string fixture = CreateDataDirFilename("data/smoke-trace-160.ns_movements");

  NS_TEST_ASSERT_MSG_EQ(Parse({"--mobilityModel=trace"}).second, false, "trace path is required");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--mobilityModel=trace", "--mobilityTrace=" + fixture + ".missing"}).second,
      false,
      "missing trace file rejected");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--mobilityModel=trace", "--mobilityTrace=" + fixture}).second,
      true,
      "fixture has all 160 nodes");
  NS_TEST_ASSERT_MSG_EQ(
      Parse({"--mobilityModel=trace", "--mobilityTrace=" + fixture, "--totalNodes=161"}).second,
      false,
      "trace with fewer nodes than totalNodes rejected");

  std::string error;
  NS_TEST_ASSERT_MSG_EQ(validateNs2Trace(fixture, 160, error), true, error);
  NS_TEST_ASSERT_MSG_EQ(validateNs2Trace(fixture, 200, error), false, "only 160 nodes in fixture");
}
