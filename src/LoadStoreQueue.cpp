#include "LoadStoreQueue.h"
LoadStoreQueue::LoadStoreQueue()
    : latency(4), has_result(false), has_exception(false), store_data(0) {}
LoadStoreQueue::LoadStoreQueue(int lat)
    : latency(lat), has_result(false), has_exception(false), store_data(0) {}
bool LoadStoreQueue::canAccept() const {
  return (int) pipeline.size() < latency;
}
void LoadStoreQueue::capture(const RSEntry& entry, int unit_latency) {
  latency = std::max(1, unit_latency);
  PipelineStage pe;
  pe.rs = entry;
  pe.cycles_left = latency;
  pipeline.push_back(pe);
  has_result = false;
  has_exception = false;
}
bool LoadStoreQueue::executeCycle(std::vector<int>& Memory) {
  if (pipeline.empty())
    return false;
  has_result = false;
  has_exception = false;
  for (auto& pe : pipeline) pe.cycles_left--;
  if (!pipeline.empty() && pipeline.front().cycles_left <= 0) {
    result = UnitResult{};
    result.valid = true;
    result.rob_tag = pipeline.front().rs.dest_rob;
    result.exception = false;
    const RSEntry& cur = pipeline.front().rs;
    long long addr = (long long) cur.vj + (long long) cur.imm;
    if (cur.op == OpCode::LW) {
      result.store_addr = (int) addr;
      if (addr < 0 || addr >= (long long) Memory.size()) {
        result.exception = true;
        result.value = 0;
      } else {
        result.value = Memory[(int) addr];
      }
    } else if (cur.op == OpCode::SW) {
      if (addr < 0 || addr >= (long long) Memory.size()) {
        result.exception = true;
      }
      result.store_addr = (int) addr;
      result.store_data = cur.vk;
      store_data = cur.vk;
    }
    has_result = true;
    has_exception = result.exception;
    pipeline.pop_front();
    return true;
  }
  return false;
}
UnitResult LoadStoreQueue::takeResult() {
  has_result = false;
  return result;
}
void LoadStoreQueue::clear() {
  pipeline.clear();
  has_result = false;
  has_exception = false;
  store_data = 0;
  result = UnitResult{};
}
