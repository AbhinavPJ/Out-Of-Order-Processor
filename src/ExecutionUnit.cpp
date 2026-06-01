#include "ExecutionUnit.h"

bool ExecutionUnit::isOverflow(long long x) {
  return x > INT_MAX || x < INT_MIN;
}

void ExecutionUnit::capture(const RSEntry& entry, int unit_latency) {
  latency = std::max(1, unit_latency);
  PipelineStage pe;
  pe.rs = entry;
  pe.cycles_left = latency;
  pipeline.push_back(pe);
  has_result = false;
  has_exception = false;
}
bool ExecutionUnit::executeCycle() {
  if (pipeline.empty()) {
    return false;
  }
  has_result = false;
  has_exception = false;
  for (auto& pe : pipeline) {
    pe.cycles_left--;
  }
  if (!pipeline.empty() && pipeline.front().cycles_left <= 0) {
    result = computeResult(pipeline.front().rs);
    result.valid = true;
    result.rob_tag = pipeline.front().rs.dest_rob;
    has_result = true;
    has_exception = result.exception;
    pipeline.pop_front();
    return true;
  }
  return false;
}
UnitResult ExecutionUnit::takeResult() {
  has_result = false;
  return result;
}
void ExecutionUnit::clear() {
  pipeline.clear();
  has_result = false;
  has_exception = false;
  result = UnitResult{};
}
UnitResult ExecutionUnit::computeResult(const RSEntry& e) {
  UnitResult out{};
  out.valid = true;
  out.rob_tag = e.dest_rob;
  out.exception = false;
  long long a = e.vj;
  long long b = e.vk;
  switch (e.op) {
    case OpCode::ADD:
    case OpCode::ADDI: {
      long long v = a + b;
      out.exception = isOverflow(v);
      out.value = (int) v;
      break;
    }
    case OpCode::SUB: {
      long long v = a - b;
      out.exception = isOverflow(v);
      out.value = (int) v;
      break;
    }
    case OpCode::MUL: {
      long long v = a * b;
      out.exception = isOverflow(v);
      out.value = (int) v;
      break;
    }
    case OpCode::DIV: {
      if (b == 0) {
        out.exception = true;
        out.value = 0;
      } else {
        long long v = a / b;
        out.exception = isOverflow(v);
        out.value = (int) v;
      }
      break;
    }
    case OpCode::REM: {
      if (b == 0) {
        out.exception = true;
        out.value = 0;
      } else {
        long long v = a % b;
        out.exception = isOverflow(v);
        out.value = (int) v;
      }
      break;
    }
    case OpCode::SLT:
    case OpCode::SLTI:
      out.value = (a < b) ? 1 : 0;
      break;
    case OpCode::AND:
    case OpCode::ANDI:
      out.value = (int) a & (int) b;
      break;
    case OpCode::OR:
    case OpCode::ORI:
      out.value = (int) a | (int) b;
      break;
    case OpCode::XOR:
    case OpCode::XORI:
      out.value = (int) a ^ (int) b;
      break;
    case OpCode::BEQ:
    case OpCode::BNE:
    case OpCode::BLT:
    case OpCode::BLE: {
      bool taken = false;
      if (e.op == OpCode::BEQ)
        taken = (a == b);
      if (e.op == OpCode::BNE)
        taken = (a != b);
      if (e.op == OpCode::BLT)
        taken = (a < b);
      if (e.op == OpCode::BLE)
        taken = (a <= b);
      out.actual_taken = taken;
      out.actual_target = taken ? (e.pc + e.imm) : (e.pc + 1);
      break;
    }
    default:
      break;
  }
  return out;
}
