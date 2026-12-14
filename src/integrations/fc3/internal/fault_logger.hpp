#pragma once

namespace integrations::fc3::session {

class FaultLogger {
 public:
  FaultLogger() noexcept;

  FaultLogger(const FaultLogger&) = delete;
  FaultLogger& operator=(const FaultLogger&) = delete;

  FaultLogger(FaultLogger&&) = delete;
  FaultLogger& operator=(FaultLogger&&) = delete;

  ~FaultLogger();
};

}  // namespace integrations::fc3::session
