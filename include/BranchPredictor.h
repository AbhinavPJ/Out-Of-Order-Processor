#pragma once
#include <unordered_map>

#include "Basics.h"
class BranchPredictor {
 public:
  std::unordered_map<int, int> state;
  int total_branches = 0;
  int correct_predictions = 0;
  int predict(int current_pc, int imm, OpCode op);
  void update(int pc, bool actual_taken, bool was_correct);
};