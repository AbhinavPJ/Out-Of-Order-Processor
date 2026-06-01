#pragma once
#include <climits>
#include <deque>
#include <iostream>
#include <string>
#include <vector>

#include "Basics.h"
struct PipelineStage {
  RSEntry rs;
  int cycles_left = 0;
};
struct UnitResult {
  bool valid = false;
  int rob_tag = -1;
  int value = 0;
  bool exception = false;
  bool actual_taken = false;
  int actual_target = -1;
  int store_addr = 0;
  int store_data = 0;
};
class ExecutionUnit {
 public:
  UnitType name;
  int latency;
  bool has_result = false;
  bool has_exception = false;
  std::deque<PipelineStage> pipeline;
  UnitResult result;
  ExecutionUnit() : name(UnitType::ADDER), latency(1) {}
  ExecutionUnit(UnitType t, int lat) : name(t), latency(lat) {}
  bool canAccept() const { return (int) pipeline.size() < latency; }
  void capture(const RSEntry& entry, int unit_latency);
  bool executeCycle();
  UnitResult takeResult();
  void clear();
  UnitResult computeResult(const RSEntry& e);

 private:
  bool isOverflow(long long x);
};