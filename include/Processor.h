#pragma once
#include <algorithm>
#include <climits>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "Basics.h"
#include "BranchPredictor.h"
#include "ExecutionUnit.h"
#include "LoadStoreQueue.h"
class Processor {
 public:
  int pc;
  int clock_cycle;
  bool halted;
  std::vector<Instruction> inst_memory;
  std::vector<int> ARF;
  std::vector<int> Memory;
  bool exception;
  std::vector<int> RAT;
  std::vector<ROBEntry> ROB;
  int rob_head;
  int rob_tail;
  int rob_count;
  std::vector<RSEntry> RS;
  std::vector<ExecutionUnit> units;
  LoadStoreQueue LSQ;
  BranchPredictor bp;
  ProcessorConfig cfg;
  long long next_seq;
  bool fetched_valid;
  Instruction fetched_inst;
  bool suppress_fetch_this_cycle;
  Processor(ProcessorConfig& config);
  void initUnits();
  bool isBranchOp(OpCode op);
  bool isJumpOp(OpCode op);
  bool isImmediateALU(OpCode op);
  UnitType unitForOp(OpCode op);
  int latencyFor(OpCode op);
  int unitIndex(UnitType type);
  int rsLimit(UnitType type);
  int rsCount(UnitType type);
  bool rsFull(UnitType type);
  bool robFull();
  bool robEmpty();
  int allocateROB(const Instruction& inst);
  void popROBHead();
  int findFreeRS();
  void freeRAT(int reg, int tag);
  bool isWritebackOp(OpCode op);
  void resolveSource(int reg, int& val, int& tag);
  bool isLsqOldest(const RSEntry& candidate);
  void loadProgram(const std::string& filename);
  Instruction parseInstruction(const std::string& line);
  int parseReg(const std::string& s);
  void parseMemAddr(const std::string& s, int& offset, int& reg);
  void stageFetch();
  void stageDecode();
  void stageExecuteAndBroadcast();
  void stageCommit();
  void flush();
  bool step();
  void dumpArchitecturalState();
};