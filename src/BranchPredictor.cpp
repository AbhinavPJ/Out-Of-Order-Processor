#include "BranchPredictor.h"
int BranchPredictor::predict(int current_pc, int imm, OpCode op) {
  if (state[current_pc] <= 1) {
    return current_pc + imm;
  } else {
    return current_pc + 1;
  }
}
void BranchPredictor::update(int pc, bool actual_taken, bool was_correct) {
  total_branches++;
  if (was_correct) {
    correct_predictions++;
  }
  int s = state[pc];
  if (actual_taken) {
    if (s != 0)
      state[pc]--;
  } else {
    if (s != 3)
      state[pc]++;
  }
}
