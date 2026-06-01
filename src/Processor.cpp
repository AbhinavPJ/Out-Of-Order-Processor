#include "Processor.h"
Processor::Processor(ProcessorConfig& config) : cfg(config) {
  pc = 0;
  clock_cycle = 0;
  exception = false;
  halted = false;
  ARF.resize(config.num_regs, 0);
  Memory.resize(config.mem_size, 0);
  RAT.resize(config.num_regs, -1);
  ROB.resize(config.rob_size);
  int total_rs = config.adder_rs_size + config.mult_rs_size +
                 config.div_rs_size + config.br_rs_size + config.logic_rs_size +
                 config.lsq_rs_size;
  RS.resize(total_rs);
  rob_head = 0;
  rob_tail = 0;
  rob_count = 0;
  next_seq = 0;
  fetched_valid = false;
  initUnits();
}
void Processor::initUnits() {
  units.resize(5);
  for (auto& u : units) u.clear();
  units[0].name = UnitType::ADDER;
  units[1].name = UnitType::MULTIPLIER;
  units[2].name = UnitType::DIVIDER;
  units[3].name = UnitType::LOGIC;
  units[4].name = UnitType::BRANCH;
  LSQ.clear();
}
bool Processor::isBranchOp(OpCode op) {
  return op == OpCode::BEQ || op == OpCode::BNE || op == OpCode::BLT ||
         op == OpCode::BLE;
}
bool Processor::isJumpOp(OpCode op) {
  return op == OpCode::J;
}
bool Processor::isImmediateALU(OpCode op) {
  return op == OpCode::ADDI || op == OpCode::SLTI || op == OpCode::ANDI ||
         op == OpCode::ORI || op == OpCode::XORI;
}
UnitType Processor::unitForOp(OpCode op) {
  switch (op) {
    case OpCode::ADD:
    case OpCode::SUB:
    case OpCode::ADDI:
    case OpCode::SLT:
    case OpCode::SLTI:
      return UnitType::ADDER;
    case OpCode::MUL:
      return UnitType::MULTIPLIER;
    case OpCode::DIV:
    case OpCode::REM:
      return UnitType::DIVIDER;
    case OpCode::AND:
    case OpCode::OR:
    case OpCode::XOR:
    case OpCode::ANDI:
    case OpCode::ORI:
    case OpCode::XORI:
      return UnitType::LOGIC;
    case OpCode::BEQ:
    case OpCode::BNE:
    case OpCode::BLT:
    case OpCode::BLE:
      return UnitType::BRANCH;
    case OpCode::LW:
    case OpCode::SW:
      return UnitType::LOADSTORE;
    default:
      return UnitType::BRANCH;
  }
}
int Processor::latencyFor(OpCode op) {
  UnitType u = unitForOp(op);
  switch (u) {
    case UnitType::ADDER:
    case UnitType::BRANCH:
      return cfg.add_lat;
    case UnitType::MULTIPLIER:
      return cfg.mul_lat;
    case UnitType::DIVIDER:
      return cfg.div_lat;
    case UnitType::LOGIC:
      return cfg.logic_lat;
    case UnitType::LOADSTORE:
      return cfg.mem_lat;
    default:
      return 1;
  }
}
int Processor::unitIndex(UnitType type) {
  switch (type) {
    case UnitType::ADDER:
      return 0;
    case UnitType::MULTIPLIER:
      return 1;
    case UnitType::DIVIDER:
      return 2;
    case UnitType::LOGIC:
      return 3;
    case UnitType::BRANCH:
      return 4;
    default:
      return -1;
  }
}
int Processor::rsLimit(UnitType type) {
  switch (type) {
    case UnitType::ADDER:
      return cfg.adder_rs_size;
    case UnitType::MULTIPLIER:
      return cfg.mult_rs_size;
    case UnitType::DIVIDER:
      return cfg.div_rs_size;
    case UnitType::BRANCH:
      return cfg.br_rs_size;
    case UnitType::LOGIC:
      return cfg.logic_rs_size;
    case UnitType::LOADSTORE:
      return cfg.lsq_rs_size;
    default:
      return 0;
  }
}
int Processor::rsCount(UnitType type) {
  int count = 0;
  for (auto& x : RS) count += (x.busy && unitForOp(x.op) == type);
  return count;
}
bool Processor::rsFull(UnitType type) {
  return rsCount(type) >= rsLimit(type);
}
bool Processor::robFull() {
  return rob_count >= (int) ROB.size();
}
bool Processor::robEmpty() {
  return rob_count == 0;
}
int Processor::allocateROB(const Instruction& inst) {
  if (robFull())
    return -1;
  int idx = rob_tail;
  rob_tail = (rob_tail + 1) % (int) ROB.size();
  rob_count++;
  ROB[idx] = ROBEntry{};
  ROB[idx].valid = true;
  ROB[idx].pc = inst.pc;
  ROB[idx].op = inst.op;
  ROB[idx].predicted_target = inst.pc + 1;
  ROB[idx].actual_target = inst.pc + 1;
  ROB[idx].seq = next_seq++;
  return idx;
}
void Processor::popROBHead() {
  ROB[rob_head] = ROBEntry{};
  rob_head = (rob_head + 1) % (int) ROB.size();
  rob_count--;
}
int Processor::findFreeRS() {
  for (int i = 0; i < (int) RS.size(); i++) {
    if (!RS[i].busy)
      return i;
  }
  return -1;
}
void Processor::freeRAT(int reg, int tag) {
  if (reg >= 0 && reg < (int) RAT.size() && RAT[reg] == tag) {
    RAT[reg] = -1;
  }
}
bool Processor::isWritebackOp(OpCode op) {
  return op != OpCode::SW && op != OpCode::BEQ && op != OpCode::BNE &&
         op != OpCode::BLT && op != OpCode::BLE && op != OpCode::J;
}
void Processor::resolveSource(int reg, int& val, int& tag) {
  if (reg < 0) {
    val = 0;
    tag = -1;
    return;
  }
  if (reg == 0) {
    val = 0;
    tag = -1;
    return;
  }
  if (RAT[reg] == -1) {
    val = ARF[reg];
    tag = -1;
  } else {
    int producer = RAT[reg];
    if (ROB[producer].valid && ROB[producer].ready) {
      val = ROB[producer].value;
      tag = -1;
    } else {
      val = 0;
      tag = producer;
    }
  }
}
bool Processor::isLsqOldest(const RSEntry& candidate) {
  for (const auto& e : RS) {
    if (!e.busy || unitForOp(e.op) != UnitType::LOADSTORE || e.issued)
      continue;
    if (e.seq < candidate.seq)
      return false;
  }
  return true;
}
void Processor::loadProgram(const std::string& filename) {
  std::ifstream file(filename);
  if (!file.is_open())
    throw std::runtime_error("Cannot open file: " + filename);
  std::string line;
  int mem_offset = 0;
  while (std::getline(file, line)) {
    size_t start = 0;
    while (start < line.size() &&
           (line[start] == ' ' || line[start] == '\t' || line[start] == '\r' ||
            line[start] == '\n')) {
      start++;
    }
    if (start == line.size())
      continue;
    size_t end = line.size();
    while (end > start && (line[end - 1] == ' ' || line[end - 1] == '\t' ||
                           line[end - 1] == '\r' || line[end - 1] == '\n')) {
      end--;
    }
    line = line.substr(start, end - start);
    if (line.empty())
      continue;
    if (line.substr(0, 5) == ".DATA") {
      std::istringstream iss(line.substr(5));
      int val;
      mem_offset = 0;
      while (iss >> val) {
        if (mem_offset < (int) Memory.size())
          Memory[mem_offset] = val;
        mem_offset++;
      }
      continue;
    }
    Instruction inst = parseInstruction(line);
    inst.pc = (int) inst_memory.size();
    inst_memory.push_back(inst);
  }
  file.close();
}
Instruction Processor::parseInstruction(const std::string& line) {
  Instruction inst{};
  inst.dest = -1;
  inst.src1 = -1;
  inst.src2 = -1;
  inst.imm = 0;
  inst.pc = 0;
  std::istringstream iss(line);
  std::string op_str;
  iss >> op_str;
  for (auto& c : op_str) c = tolower(c);
  if (op_str == "add")
    inst.op = OpCode::ADD;
  else if (op_str == "sub")
    inst.op = OpCode::SUB;
  else if (op_str == "addi")
    inst.op = OpCode::ADDI;
  else if (op_str == "mul")
    inst.op = OpCode::MUL;
  else if (op_str == "div")
    inst.op = OpCode::DIV;
  else if (op_str == "rem")
    inst.op = OpCode::REM;
  else if (op_str == "lw")
    inst.op = OpCode::LW;
  else if (op_str == "sw")
    inst.op = OpCode::SW;
  else if (op_str == "beq")
    inst.op = OpCode::BEQ;
  else if (op_str == "bne")
    inst.op = OpCode::BNE;
  else if (op_str == "blt")
    inst.op = OpCode::BLT;
  else if (op_str == "ble")
    inst.op = OpCode::BLE;
  else if (op_str == "j")
    inst.op = OpCode::J;
  else if (op_str == "slt")
    inst.op = OpCode::SLT;
  else if (op_str == "slti")
    inst.op = OpCode::SLTI;
  else if (op_str == "and")
    inst.op = OpCode::AND;
  else if (op_str == "or")
    inst.op = OpCode::OR;
  else if (op_str == "xor")
    inst.op = OpCode::XOR;
  else if (op_str == "andi")
    inst.op = OpCode::ANDI;
  else if (op_str == "ori")
    inst.op = OpCode::ORI;
  else if (op_str == "xori")
    inst.op = OpCode::XORI;
  switch (inst.op) {
    case OpCode::ADD:
    case OpCode::SUB:
    case OpCode::MUL:
    case OpCode::DIV:
    case OpCode::REM:
    case OpCode::SLT:
    case OpCode::AND:
    case OpCode::OR:
    case OpCode::XOR: {
      std::string rd, rs1, rs2;
      iss >> rd >> rs1 >> rs2;
      inst.dest = parseReg(rd);
      inst.src1 = parseReg(rs1);
      inst.src2 = parseReg(rs2);
      break;
    }
    case OpCode::ADDI:
    case OpCode::SLTI:
    case OpCode::ANDI:
    case OpCode::ORI:
    case OpCode::XORI: {
      std::string rd, rs1, imm;
      iss >> rd >> rs1 >> imm;
      inst.dest = parseReg(rd);
      inst.src1 = parseReg(rs1);
      inst.imm = std::stoi(imm);
      break;
    }
    case OpCode::LW: {
      std::string rd, addr;
      iss >> rd >> addr;
      inst.dest = parseReg(rd);
      parseMemAddr(addr, inst.imm, inst.src1);
      break;
    }
    case OpCode::SW: {
      std::string rs2, addr;
      iss >> rs2 >> addr;
      inst.src2 = parseReg(rs2);
      parseMemAddr(addr, inst.imm, inst.src1);
      break;
    }
    case OpCode::BEQ:
    case OpCode::BNE:
    case OpCode::BLT:
    case OpCode::BLE: {
      std::string rs1, rs2, offset;
      iss >> rs1 >> rs2 >> offset;
      inst.src1 = parseReg(rs1);
      inst.src2 = parseReg(rs2);
      inst.imm = std::stoi(offset);
      break;
    }
    case OpCode::J: {
      std::string offset;
      iss >> offset;
      inst.imm = std::stoi(offset);
      break;
    }
    default:
      break;
  }
  return inst;
}
int Processor::parseReg(const std::string& s) {
  std::string r = s;
  while (!r.empty() && (r.back() == ',' || r.back() == ' ')) r.pop_back();
  if (!r.empty() && r[0] == 'x')
    r = r.substr(1);
  return std::stoi(r);
}
void Processor::parseMemAddr(const std::string& s, int& offset, int& reg) {
  size_t paren = s.find('(');
  if (paren != std::string::npos) {
    offset = std::stoi(s.substr(0, paren));
    std::string reg_str = s.substr(paren + 1);
    if (!reg_str.empty() && reg_str.back() == ')')
      reg_str.pop_back();
    reg = parseReg(reg_str);
  }
}
void Processor::stageFetch() {
  if (fetched_valid)
    return;
  if (pc < 0 || pc >= (int) inst_memory.size())
    return;
  fetched_inst = inst_memory[pc];
  fetched_valid = true;
  if (isBranchOp(fetched_inst.op)) {
    pc = bp.predict(fetched_inst.pc, fetched_inst.imm, fetched_inst.op);
  } else if (isJumpOp(fetched_inst.op)) {
    pc = fetched_inst.pc + fetched_inst.imm;
  } else {
    pc = fetched_inst.pc + 1;
  }
}
void Processor::stageDecode() {
  if (!fetched_valid)
    return;
  Instruction inst = fetched_inst;
  UnitType type = unitForOp(inst.op);
  if (robFull())
    return;
  if (!isJumpOp(inst.op) && rsFull(type))
    return;
  int rob_tag = allocateROB(inst);
  if (rob_tag < 0)
    return;
  ROBEntry& rob = ROB[rob_tag];
  if (isBranchOp(inst.op)) {
    rob.is_branch = true;
    rob.predicted_taken = (bp.state[inst.pc] <= 1);
    rob.predicted_target =
        rob.predicted_taken ? (inst.pc + inst.imm) : (inst.pc + 1);
  } else if (isJumpOp(inst.op)) {
    rob.is_jump = true;
    rob.predicted_taken = true;
    rob.predicted_target = inst.pc + inst.imm;
    rob.actual_taken = true;
    rob.actual_target = inst.pc + inst.imm;
    rob.ready = true;
    rob.ready_cycle = clock_cycle;
  }
  if (!isJumpOp(inst.op)) {
    int slot = findFreeRS();
    if (slot < 0) {
      ROB[rob_tag] = ROBEntry{};
      rob_tail = (rob_tail - 1 + (int) ROB.size()) % (int) ROB.size();
      rob_count--;
      return;
    }
    RSEntry& e = RS[slot];
    e = RSEntry{};
    e.busy = true;
    e.issued = false;
    e.just_dispatched = true;
    e.op = inst.op;
    e.dest_rob = rob_tag;
    e.imm = inst.imm;
    e.pc = inst.pc;
    e.seq = rob.seq;
    resolveSource(inst.src1, e.vj, e.qj);
    if (isImmediateALU(inst.op)) {
      e.vk = inst.imm;
      e.qk = -1;
    } else if (inst.op == OpCode::LW) {
      e.vk = 0;
      e.qk = -1;
    } else {
      resolveSource(inst.src2, e.vk, e.qk);
    }
  }
  if (isWritebackOp(inst.op) && inst.dest > 0) {
    RAT[inst.dest] = rob_tag;
  }
  if (isWritebackOp(inst.op))
    rob.dest_reg = inst.dest;
  if (inst.op == OpCode::SW)
    rob.is_store = true;
  fetched_valid = false;
}
void Processor::stageExecuteAndBroadcast() {
  const std::vector<UnitType> issue_order = {
      UnitType::ADDER, UnitType::MULTIPLIER, UnitType::DIVIDER,
      UnitType::LOGIC, UnitType::BRANCH,     UnitType::LOADSTORE};
  for (UnitType type : issue_order) {
    int chosen = -1;
    for (int i = 0; i < (int) RS.size(); i++) {
      const auto& e = RS[i];
      if (!e.busy || e.issued || unitForOp(e.op) != type)
        continue;
      if (e.just_dispatched)
        continue;
      if (e.qj != -1 || e.qk != -1)
        continue;
      if (type == UnitType::LOADSTORE && !isLsqOldest(e))
        continue;
      if (chosen == -1 || e.seq < RS[chosen].seq)
        chosen = i;
    }
    if (chosen != -1) {
      int lat = latencyFor(RS[chosen].op);
      if (type == UnitType::LOADSTORE) {
        if (LSQ.canAccept()) {
          LSQ.capture(RS[chosen], lat);
          RS[chosen].issued = true;
        }
      } else {
        int idx = unitIndex(type);
        if (idx >= 0 && units[idx].canAccept()) {
          units[idx].capture(RS[chosen], lat);
          RS[chosen].issued = true;
        }
      }
    }
  }
  std::vector<UnitResult> cdb_results;
  for (auto& unit : units) {
    if (!unit.executeCycle())
      continue;
    UnitResult out = unit.takeResult();
    cdb_results.push_back(out);
    for (auto& e : RS) {
      if (e.busy && e.issued && e.dest_rob == out.rob_tag) {
        e = RSEntry{};
        break;
      }
    }
  }
  if (LSQ.executeCycle(Memory)) {
    UnitResult out = LSQ.takeResult();
    if (out.valid && !out.exception) {
      int rob_tag = out.rob_tag;
      if (ROB[rob_tag].valid && ROB[rob_tag].op == OpCode::LW) {
        int load_addr = out.store_addr;
        int forwarded_val = out.value;
        bool found_fwd = false;
        int idx = rob_head;
        for (int c = 0; c < rob_count; c++) {
          if (idx == rob_tag)
            break;
          const ROBEntry& entry = ROB[idx];
          if (entry.valid && entry.ready && entry.op == OpCode::SW &&
              !entry.exception && entry.store_addr == load_addr) {
            forwarded_val = entry.store_data;
            found_fwd = true;
          }
          idx = (idx + 1) % (int) ROB.size();
        }
        if (found_fwd)
          out.value = forwarded_val;
      }
    }
    cdb_results.push_back(out);
    for (auto& e : RS) {
      if (e.busy && e.issued && e.dest_rob == out.rob_tag) {
        e = RSEntry{};
        break;
      }
    }
  }
  for (const auto& res : cdb_results) {
    if (!res.valid)
      continue;
    ROBEntry& rob = ROB[res.rob_tag];
    if (!rob.valid)
      continue;
    rob.ready = true;
    rob.ready_cycle = clock_cycle;
    rob.value = res.value;
    rob.exception = res.exception;
    rob.store_addr = res.store_addr;
    rob.store_data = res.store_data;
    rob.actual_taken = res.actual_taken;
    rob.actual_target = res.actual_target;
    for (auto& e : RS) {
      if (!e.busy)
        continue;
      if (e.qj != -1 && e.qj == res.rob_tag) {
        e.qj = -1;
        e.vj = res.value;
      }
      if (e.qk != -1 && e.qk == res.rob_tag) {
        e.qk = -1;
        e.vk = res.value;
      }
    }
  }
  for (auto& e : RS) {
    if (e.busy && e.just_dispatched)
      e.just_dispatched = false;
  }
}
void Processor::stageCommit() {
  if (robEmpty())
    return;
  ROBEntry& head = ROB[rob_head];
  if (!head.valid || !head.ready)
    return;
  if (head.ready_cycle == clock_cycle)
    return;
  if (head.exception) {
    pc = head.pc;
    exception = true;
    flush();
    halted = true;
    return;
  }
  if (head.is_store) {
    if (head.store_addr >= 0 && head.store_addr < (int) Memory.size()) {
      Memory[head.store_addr] = head.store_data;
    }
  }
  if (isWritebackOp(head.op) && head.dest_reg > 0 &&
      head.dest_reg < (int) ARF.size()) {
    ARF[head.dest_reg] = head.value;
    freeRAT(head.dest_reg, rob_head);
  }
  bool needs_flush = false;
  int corrected_pc = pc;
  if (head.is_branch) {
    bool predicted_taken = head.predicted_taken;
    bool actual_taken = head.actual_taken;
    bool was_correct =
        predicted_taken == actual_taken &&
        (!actual_taken || head.predicted_target == head.actual_target);
    bp.update(head.pc, head.actual_taken, was_correct);
    if (!was_correct) {
      needs_flush = true;
      corrected_pc = head.actual_target;
    }
  } else if (head.is_jump) {
    if (head.predicted_target != head.actual_target) {
      needs_flush = true;
      corrected_pc = head.actual_target;
    }
  }
  popROBHead();
  if (needs_flush) {
    suppress_fetch_this_cycle =
        (corrected_pc >= 0 && corrected_pc < (int) inst_memory.size());
    flush();
    pc = corrected_pc;
  }
}
void Processor::flush() {
  fetched_valid = false;
  for (auto& e : RS) e = RSEntry{};
  for (auto& e : ROB) e = ROBEntry{};
  std::fill(RAT.begin(), RAT.end(), -1);
  rob_head = 0;
  rob_tail = 0;
  rob_count = 0;
  initUnits();
}
bool Processor::step() {
  if (halted)
    return false;
  suppress_fetch_this_cycle = false;
  stageDecode();
  stageExecuteAndBroadcast();
  stageCommit();
  if (halted) {
    clock_cycle++;
    return false;
  }
  if (!suppress_fetch_this_cycle)
    stageFetch();
  clock_cycle++;
  bool rs_busy = false;
  for (const auto& e : RS) {
    if (e.busy) {
      rs_busy = true;
      break;
    }
  }
  bool done = (pc < 0 || pc >= (int) inst_memory.size()) && !fetched_valid &&
              robEmpty() && !rs_busy;
  return !done;
}
void Processor::dumpArchitecturalState() {
  std::cout << "\n=== ARCHITECTURAL STATE (CYCLE " << clock_cycle
            << ") ===" << std::endl;
  for (int i = 0; i < (int) ARF.size(); i++) {
    std::cout << "x" << i << ": " << std::setw(4) << ARF[i] << " | ";
    if ((i + 1) % 8 == 0)
      std::cout << std::endl;
  }
  if (exception) {
    std::cout << "EXCEPTION raised by instruction " << pc + 1 << std::endl;
  }
  std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/"
            << bp.total_branches << " correct." << std::endl;
}
