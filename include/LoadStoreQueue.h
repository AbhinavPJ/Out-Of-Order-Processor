#pragma once
#include <climits>
#include <deque>
#include <iostream>
#include <string>
#include <vector>

#include "Basics.h"
#include "ExecutionUnit.h"
class LoadStoreQueue {
 public:
  int latency;
  bool has_result;
  bool has_exception;
  int store_data;
  std::deque<PipelineStage> pipeline;
  UnitResult result;
  LoadStoreQueue();
  LoadStoreQueue(int lat);
  bool canAccept() const;
  void capture(const RSEntry& entry, int unit_latency);
  bool executeCycle(std::vector<int>& Memory);
  UnitResult takeResult();
  void clear();
};