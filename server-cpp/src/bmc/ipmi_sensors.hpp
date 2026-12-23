#pragma once

// The host's sensors (the agent's readings that Redfish serves too) as an IPMI sensor data repository: `ipmitool sdr`,
// `sensor`, ipmi_exporter, lm-sensors-like collectors. Temperatures, fans, voltages, currents and power; IPMI has no
// thresholds to tell, the agent does not know them.
//
// A reading is one byte with a scale in the sensor's record. The scale fits the largest value seen so far, so the
// records change, and a client reads them again, only when a sensor passes its range. A sensor keeps its number while
// the service runs; one that is missing from the agent's report, or a silent agent, reads as unavailable.

#include "bmc/redfish.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nkos::bmc::ipmi {

using Bytes = std::vector<std::uint8_t>;

class Sensors {
public:
	std::shared_ptr<redfish::Sensors> source;

	// Whether the host's sensors are on.
	bool on();
	// A command of the Sensor or Storage function: the completion code and the data. now: wall-clock nanoseconds.
	std::pair<std::uint8_t, Bytes> command(std::uint8_t net_fn, std::uint8_t cmd, const Bytes &data, std::int64_t now);

private:
	struct Sensor {
		std::string id, name;
		std::uint8_t type = 0, unit = 0, entity = 0;
		bool is_signed = false, present = false;
		int multiplier = 0, exponent = 0;  // one step of the byte is multiplier * 10^exponent; 0: only zeros so far
		double value = 0;
		double step() const;
		// Takes the reading; whether the scale had to change for it.
		bool take(double reading);
		std::uint8_t raw() const;
	};
	void refresh(std::int64_t now);
	std::string name_for(const redfish::Reading &reading) const;
	Bytes record(std::size_t index) const;
	std::pair<std::uint8_t, Bytes> repository(std::uint8_t cmd, const Bytes &data);

	std::vector<Sensor> list_;  // number and record ID: the place + 1
	std::int64_t read_at_ = 0;
	std::uint32_t changed_at_ = 0;  // seconds
	std::uint16_t reservation_ = 0;
};

} // namespace nkos::bmc::ipmi
