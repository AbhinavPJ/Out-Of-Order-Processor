#pragma once
#include <climits>
#include <string>
enum class OpCode {
  ADD,
  SUB,
  ADDI,
  MUL,
  DIV,
  REM,
  LW,
  SW,
  BEQ,
  BNE,
  BLT,
  BLE,
  J,
  SLT,
  SLTI,
  AND,
  OR,
  XOR,
  ANDI,
  ORI,
  XORI
};
enum class UnitType { ADDER, MULTIPLIER, DIVIDER, LOADSTORE, BRANCH, LOGIC };
struct Instruction {
  OpCode op;
  int dest;
  int src1;
  int src2;
  int imm;
  int pc;
};
struct ProcessorConfig {
  int num_regs = 32;
  int rob_size = 64;
  int mem_size = 1024;
  int logic_lat = 1;
  int add_lat = 2;
  int mul_lat = 4;
  int div_lat = 5;
  int mem_lat = 4;
  int logic_rs_size = 4;
  int adder_rs_size = 4;
  int mult_rs_size = 2;
  int div_rs_size = 2;
  int br_rs_size = 2;
  int lsq_rs_size = 32;
};
struct ROBEntry {
  bool valid = false;
  bool ready = false;
  int ready_cycle = -1;
  int dest_reg = -1;
  int value = 0;
  int pc = -1;
  OpCode op;
  bool exception = false;
  bool is_branch = false;
  bool is_jump = false;
  bool predicted_taken = false;
  int predicted_target = -1;
  bool actual_taken = false;
  int actual_target = -1;
  bool is_store = false;
  int store_addr = -1;
  int store_data = 0;
  long long seq = -1;
};
struct RSEntry {
  bool busy = false;
  bool issued = false;
  bool just_dispatched = false;
  OpCode op;
  int vj = 0, vk = 0;
  int qj = -1, qk = -1;
  int dest_rob = -1;
  int imm = 0;
  int pc = -1;
  long long seq = 0;
};