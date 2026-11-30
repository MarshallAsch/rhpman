/// \file device-profiles.cc
/// \author Marshall Asch <masch@uoguelph.ca>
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

#include "device-profiles.h"

#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

#include <google/protobuf/io/tokenizer.h>
#include <google/protobuf/text_format.h>

#include "proto/device-profiles.pb.h"

namespace rhpman {

using namespace ns3;

namespace {

/// Collects text format syntax errors as "line:column: message".
class CollectErrors : public google::protobuf::io::ErrorCollector {
 public:
  std::string errors;

#if GOOGLE_PROTOBUF_VERSION >= 4022000
  void RecordError(int line, google::protobuf::io::ColumnNumber column, absl::string_view message)
      override {
    Add(line, column, std::string(message));
  }
#else
  void AddError(int line, int column, const std::string& message) override {
    Add(line, column, message);
  }
#endif

 private:
  void Add(int line, int column, const std::string& message) {
    if (!errors.empty()) errors += "; ";
    errors += std::to_string(line + 1) + ":" + std::to_string(column + 1) + ": " + message;
  }
};

const std::map<std::string, energy::BatteryModel>& Presets() {
  static const std::map<std::string, energy::BatteryModel> presets = {
      {"PANASONIC_HHR650D_NIMH", energy::PANASONIC_HHR650D_NIMH},
      {"CSB_GP1272_LEADACID", energy::CSB_GP1272_LEADACID},
      {"PANASONIC_CGR18650DA_LION", energy::PANASONIC_CGR18650DA_LION},
      {"RSPRO_LGP12100_LEADACID", energy::RSPRO_LGP12100_LEADACID},
      {"PANASONIC_N700AAC_NICD", energy::PANASONIC_N700AAC_NICD},
  };
  return presets;
}

bool Fail(std::string& error, const std::string& where, const std::string& what) {
  error = where + ": " + what;
  return false;
}

bool ReadRange(
    const config::Range& in,
    bool present,
    const std::string& where,
    double lo,
    double hi,
    UniformRange& out,
    std::string& error) {
  if (!present || !in.has_min() || !in.has_max()) {
    return Fail(error, where, "needs both min and max");
  }
  if (!std::isfinite(in.min()) || !std::isfinite(in.max()) || in.min() > in.max()) {
    return Fail(error, where, "min must not be greater than max");
  }
  if (in.min() < lo || in.max() > hi) {
    std::ostringstream ss;
    ss << "must lie within [" << lo << ", " << hi << "]";
    return Fail(error, where, ss.str());
  }
  out.min = in.min();
  out.max = in.max();
  return true;
}

bool Positive(double value, const std::string& where, std::string& error) {
  if (!(value > 0) || !std::isfinite(value)) return Fail(error, where, "must be > 0");
  return true;
}

bool NonNegative(double value, const std::string& where, std::string& error) {
  if (!(value >= 0) || !std::isfinite(value)) return Fail(error, where, "must be >= 0");
  return true;
}

bool ReadBattery(
    const config::Battery& in,
    const std::string& where,
    BatteryParameters& out,
    std::string& error) {
  if (in.has_preset()) {
    auto it = Presets().find(in.preset());
    if (it == Presets().end()) {
      std::string names;
      for (const auto& [name, id] : Presets()) {
        names += (names.empty() ? "" : ", ") + name;
      }
      return Fail(
          error,
          where + ".preset",
          "unknown preset '" + in.preset() + "' (one of " + names + ")");
    }
    const auto& p = energy::g_batteryPreset[it->second];
    out.type = p.batteryType;
    out.fullVoltage = p.vFull;
    out.maxCapacity = p.qMax;
    out.nominalVoltage = p.vNom;
    out.nominalCapacity = p.qNom;
    out.exponentialVoltage = p.vExp;
    out.exponentialCapacity = p.qExp;
    out.internalResistance = p.internalResistance;
    out.typicalCurrent = p.typicalCurrent;
    out.cutoffVoltage = p.cuttoffVoltage;
  } else if (
      !in.has_full_voltage_v() || !in.has_max_capacity_ah() || !in.has_nominal_voltage_v() ||
      !in.has_nominal_capacity_ah() || !in.has_exponential_voltage_v() ||
      !in.has_exponential_capacity_ah() || !in.has_internal_resistance_ohm() ||
      !in.has_typical_current_a() || !in.has_cutoff_voltage_v()) {
    return Fail(error, where, "needs a preset or every explicit battery parameter");
  }

  if (in.has_full_voltage_v()) out.fullVoltage = in.full_voltage_v();
  if (in.has_max_capacity_ah()) out.maxCapacity = in.max_capacity_ah();
  if (in.has_nominal_voltage_v()) out.nominalVoltage = in.nominal_voltage_v();
  if (in.has_nominal_capacity_ah()) out.nominalCapacity = in.nominal_capacity_ah();
  if (in.has_exponential_voltage_v()) out.exponentialVoltage = in.exponential_voltage_v();
  if (in.has_exponential_capacity_ah()) out.exponentialCapacity = in.exponential_capacity_ah();
  if (in.has_internal_resistance_ohm()) out.internalResistance = in.internal_resistance_ohm();
  if (in.has_typical_current_a()) out.typicalCurrent = in.typical_current_a();
  if (in.has_cutoff_voltage_v()) out.cutoffVoltage = in.cutoff_voltage_v();

  if (in.has_design_capacity_ah()) {
    if (!Positive(in.design_capacity_ah(), where + ".design_capacity_ah", error)) return false;
    double k = in.design_capacity_ah() / out.maxCapacity;
    out.maxCapacity *= k;
    out.nominalCapacity *= k;
    out.exponentialCapacity *= k;
    out.typicalCurrent *= k;
    out.internalResistance /= k;
  }

  if (!Positive(out.fullVoltage, where + ".full_voltage_v", error) ||
      !Positive(out.maxCapacity, where + ".max_capacity_ah", error) ||
      !Positive(out.nominalVoltage, where + ".nominal_voltage_v", error) ||
      !Positive(out.nominalCapacity, where + ".nominal_capacity_ah", error) ||
      !Positive(out.exponentialVoltage, where + ".exponential_voltage_v", error) ||
      !Positive(out.exponentialCapacity, where + ".exponential_capacity_ah", error) ||
      !NonNegative(out.internalResistance, where + ".internal_resistance_ohm", error) ||
      !Positive(out.typicalCurrent, where + ".typical_current_a", error) ||
      !Positive(out.cutoffVoltage, where + ".cutoff_voltage_v", error)) {
    return false;
  }
  if (!(out.cutoffVoltage < out.nominalVoltage && out.nominalVoltage < out.fullVoltage)) {
    return Fail(error, where, "needs cutoff_voltage_v < nominal_voltage_v < full_voltage_v");
  }
  if (!(out.nominalCapacity < out.maxCapacity)) {
    return Fail(error, where, "needs nominal_capacity_ah < max_capacity_ah");
  }
  return true;
}

}  // namespace

bool ParseDeviceProfiles(
    const std::string& text,
    DeviceProfilesConfig& config,
    std::string& error) {
  config::DeviceProfiles in;
  CollectErrors errors;
  google::protobuf::TextFormat::Parser parser;
  parser.RecordErrorsTo(&errors);
  if (!parser.ParseFromString(text, &in)) {
    error = "syntax error: " + (errors.errors.empty() ? std::string("unknown") : errors.errors);
    return false;
  }

  DeviceProfilesConfig out;
  if (in.profile_size() == 0) return Fail(error, "profile", "at least one profile is needed");

  double totalWeight = 0;
  for (int i = 0; i < in.profile_size(); i++) {
    const auto& p = in.profile(i);
    DeviceProfileConfig profile;
    profile.name = p.has_name() ? p.name() : "profile " + std::to_string(i);
    std::string where = "profile '" + profile.name + "'";

    if (!p.has_weight()) return Fail(error, where + ".weight", "is required");
    if (!NonNegative(p.weight(), where + ".weight", error)) return false;
    profile.weight = p.weight();
    totalWeight += p.weight();

    if (!p.has_battery()) return Fail(error, where + ".battery", "is required");
    if (!ReadBattery(p.battery(), where + ".battery", profile.battery, error)) return false;

    if (!ReadRange(
            p.state_of_health().capacity(),
            p.has_state_of_health() && p.state_of_health().has_capacity(),
            where + ".state_of_health.capacity",
            1e-3,
            1.0,
            profile.sohCapacity,
            error)) {
      return false;
    }
    if (!ReadRange(
            p.state_of_health().resistance_factor(),
            p.has_state_of_health() && p.state_of_health().has_resistance_factor(),
            where + ".state_of_health.resistance_factor",
            1e-3,
            100.0,
            profile.sohResistance,
            error)) {
      return false;
    }

    if (!p.has_wifi()) return Fail(error, where + ".wifi", "is required");
    const auto& w = p.wifi();
    if (!w.has_idle_a() || !w.has_cca_busy_a() || !w.has_rx_a() || !w.has_tx_a()) {
      return Fail(error, where + ".wifi", "needs idle_a, cca_busy_a, rx_a and tx_a");
    }
    profile.wifi.idle = w.idle_a();
    profile.wifi.ccaBusy = w.cca_busy_a();
    profile.wifi.rx = w.rx_a();
    profile.wifi.tx = w.tx_a();
    // default to idle like WifiRadioEnergyModel does for switching
    profile.wifi.switching = w.has_switching_a() ? w.switching_a() : w.idle_a();
    profile.wifi.sleep = w.has_sleep_a() ? w.sleep_a() : w.idle_a();
    for (auto [name, value] : std::vector<std::pair<std::string, double>>{
             {"idle_a", profile.wifi.idle},
             {"cca_busy_a", profile.wifi.ccaBusy},
             {"rx_a", profile.wifi.rx},
             {"tx_a", profile.wifi.tx},
             {"switching_a", profile.wifi.switching},
             {"sleep_a", profile.wifi.sleep}}) {
      if (!NonNegative(value, where + ".wifi." + name, error)) return false;
    }

    if (p.has_usage()) {
      const auto& u = p.usage();
      if (!u.has_mean_on_s() || !u.has_mean_off_s() || !u.has_on_current_a() ||
          !u.has_off_current_a()) {
        return Fail(
            error,
            where + ".usage",
            "needs mean_on_s, mean_off_s, on_current_a and off_current_a");
      }
      if (!Positive(u.mean_on_s(), where + ".usage.mean_on_s", error) ||
          !Positive(u.mean_off_s(), where + ".usage.mean_off_s", error) ||
          !NonNegative(u.on_current_a(), where + ".usage.on_current_a", error) ||
          !NonNegative(u.off_current_a(), where + ".usage.off_current_a", error)) {
        return false;
      }
      profile.usage.enabled = true;
      profile.usage.meanOnS = u.mean_on_s();
      profile.usage.meanOffS = u.mean_off_s();
      profile.usage.onCurrentA = u.on_current_a();
      profile.usage.offCurrentA = u.off_current_a();
    }
    if (p.has_charging()) {
      const auto& c = p.charging();
      ChargingConfig& charging = profile.charging;
      if (!ReadRange(
              c.go_home_soc(),
              c.has_go_home_soc(),
              where + ".charging.go_home_soc",
              0.0,
              1.0,
              charging.goHomeSoc,
              error) ||
          !ReadRange(
              c.stop_soc(),
              c.has_stop_soc(),
              where + ".charging.stop_soc",
              1e-3,
              1.0,
              charging.stopSoc,
              error)) {
        return false;
      }
      if (!(charging.goHomeSoc.max < charging.stopSoc.min)) {
        return Fail(error, where + ".charging", "go_home_soc must lie below stop_soc");
      }
      if (!c.has_walk_speed_mps() || !c.has_charge_current_a()) {
        return Fail(error, where + ".charging", "needs walk_speed_mps and charge_current_a");
      }
      if (!Positive(c.walk_speed_mps(), where + ".charging.walk_speed_mps", error) ||
          !Positive(c.charge_current_a(), where + ".charging.charge_current_a", error)) {
        return false;
      }
      charging.walkSpeed = c.walk_speed_mps();
      charging.chargeCurrentA = c.charge_current_a();
      if (c.has_taper_start_soc()) {
        if (!(c.taper_start_soc() > 0 && c.taper_start_soc() <= 1)) {
          return Fail(error, where + ".charging.taper_start_soc", "must lie within (0, 1]");
        }
        charging.taperStartSoc = c.taper_start_soc();
      }
      if (c.has_check_interval_s()) {
        if (!Positive(c.check_interval_s(), where + ".charging.check_interval_s", error))
          return false;
        charging.checkIntervalS = c.check_interval_s();
      }
      charging.enabled = true;
    }
    out.profiles.push_back(profile);
  }
  if (!(totalWeight > 0)) return Fail(error, "profile.weight", "at least one weight must be > 0");

  if (!in.has_initial_charge()) return Fail(error, "initial_charge", "is required");
  const auto& c = in.initial_charge();
  if (!c.has_fraction_high()) return Fail(error, "initial_charge.fraction_high", "is required");
  if (!(c.fraction_high() >= 0 && c.fraction_high() <= 1)) {
    return Fail(error, "initial_charge.fraction_high", "must lie within [0, 1]");
  }
  out.initialCharge.fractionHigh = c.fraction_high();
  // a cell at 0 cannot hold the SetDrainedCapacity value (it must stay < the capacity)
  if (!ReadRange(
          c.high(),
          c.has_high(),
          "initial_charge.high",
          1e-3,
          1.0,
          out.initialCharge.high,
          error) ||
      !ReadRange(
          c.low(),
          c.has_low(),
          "initial_charge.low",
          1e-3,
          1.0,
          out.initialCharge.low,
          error)) {
    return false;
  }

  config = out;
  return true;
}

bool LoadDeviceProfiles(const std::string& path, DeviceProfilesConfig& config, std::string& error) {
  std::ifstream file(path);
  if (!file.is_open()) {
    error = "cannot open '" + path + "'";
    return false;
  }
  std::stringstream text;
  text << file.rdbuf();
  if (!ParseDeviceProfiles(text.str(), config, error)) {
    error = path + ": " + error;
    return false;
  }
  return true;
}

BatteryParameters ApplyStateOfHealth(
    const BatteryParameters& design,
    double capacityFactor,
    double resistanceFactor) {
  BatteryParameters aged = design;
  aged.maxCapacity *= capacityFactor;
  aged.nominalCapacity *= capacityFactor;
  aged.exponentialCapacity *= capacityFactor;
  aged.internalResistance *= resistanceFactor;
  return aged;
}

double DrawRange(const UniformRange& range, Ptr<UniformRandomVariable> random) {
  if (range.min == range.max) {
    // still consume a value so the draws of the other ranges do not shift
    random->GetValue();
    return range.min;
  }
  return random->GetValue(range.min, range.max);
}

double DrawInitialCharge(const InitialChargeConfig& config, Ptr<UniformRandomVariable> random) {
  bool high = random->GetValue() < config.fractionHigh;
  return DrawRange(high ? config.high : config.low, random);
}

size_t DrawProfile(const DeviceProfilesConfig& config, Ptr<UniformRandomVariable> random) {
  double total = 0;
  for (const auto& p : config.profiles) total += p.weight;
  double x = random->GetValue(0, total);
  for (size_t i = 0; i < config.profiles.size(); i++) {
    if (x < config.profiles[i].weight) return i;
    x -= config.profiles[i].weight;
  }
  // rounding at the upper end, return the last profile with a weight
  for (size_t i = config.profiles.size(); i-- > 0;) {
    if (config.profiles[i].weight > 0) return i;
  }
  return 0;
}

}  // namespace rhpman
