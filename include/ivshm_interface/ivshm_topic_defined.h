#ifndef IVSHM_TOPIC_DEFINED
#define IVSHM_TOPIC_DEFINED
#include <atomic>
#include <string>
#include <string_view>
#include <unordered_map>

namespace ivshm {  // NOLINT

enum RWMode {
  kRmode = 0,
  kWmode = 1,
};

enum ErrCode {
  kError = -1,
  kSuccess = 0,
  kServicePrepareFailed = 1,
  kSendDataTimeout = 2,
  kRecvDataTimeout = 3,
  kQueuePrepareFailed = 4,
  kIvaliedDataSize = 5,
  kRingBufferSizeNotEnough = 6,
  kRingBufferWriteFailed = 7,
  kRingBufferReadFailed = 8,
  kWaitForRingbufferEventFailed = 9,
  kWriteLockFailed = 10,
  kReadLockFailed = 11,
};

const uint64_t kTotalMemory = 8 * 1024 * 1024;  // NOLINT
namespace topic {
enum Topic {
  kAegis = 0,
  kEagle,
  kLighning,
  kHera,
  kOlympus,
};

const std::unordered_map<Topic, std::string> kTopicIdToString{
    {Topic::kAegis, "Aegis"}, {Topic::kEagle, "Eagle"},     {Topic::kLighning, "Lighning"},
    {Topic::kHera, "Hera"},   {Topic::kOlympus, "Olympus"},
};

const std::unordered_map<Topic, std::string> kTopicIdToStringShort{
    {Topic::kAegis, "Aegi"}, {Topic::kEagle, "Eagl"},   {Topic::kLighning, "Ligh"},
    {Topic::kHera, "Hera"},  {Topic::kOlympus, "Olym"},
};

inline auto EnumToString(Topic topic_id) -> std::string { return kTopicIdToString.find(topic_id)->second; }
inline auto EnumToShortString(Topic topic_id) -> std::string { return kTopicIdToStringShort.find(topic_id)->second; }

const std::unordered_map<std::string, std::string> kVirtualMachineDeviceTopic{
    std::make_pair("Aegis", "/dev/ivpci0"),    std::make_pair("Eagle", "/dev/ivpci1"),
    std::make_pair("Lighning", "/dev/ivpci2"), std::make_pair("Hera", "/dev/ivpci3"),
    std::make_pair("Olympus", "/dev/ivpci4"),
};

const std::unordered_map<std::string, Topic> kWinTopics{
    // NOLINT
    std::make_pair("Aegis", kAegis), std::make_pair("Eagle", kEagle),     std::make_pair("Lighning", kLighning),
    std::make_pair("Hera", kHera),   std::make_pair("Olympus", kOlympus),
};
}  // namespace topic
}  // namespace ivshm

#endif  // IVSHM_TOPIC_DEFINED
