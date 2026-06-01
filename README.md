# RISC-V Out-of-Order Processor Simulator

A cycle-accurate 32-bit RISC-V out-of-order processor simulator implemented in C++. The simulator utilizes Tomasulo's algorithm alongside a Reorder Buffer (ROB) to achieve out-of-order execution while strictly maintaining in-order commits and precise exception handling.

## Architecture Overview

The processor implements a 4-stage pipeline:

* **Fetch:** Fetches instructions and predicts the next program counter using a 2-bit saturating counter.
* **Decode:** Decodes instructions, updates the Register Alias Table (RAT), and allocates entries in both the Reservation Stations (RS) and the ROB.
* **Execute/Broadcast:** Processes instructions out-of-order across specialized, pipelined execution units. Once an execution unit finishes, results are immediately broadcast across a Common Data Bus (CDB) to resolve dependencies.
* **Commit:** Retires instructions in strict program order. This stage finalizes architectural state changes (register/memory writes), resolves branch mispredictions, and raises precise exceptions.

### Hardware Components

* **Reorder Buffer (ROB):** Ensures changes to the architectural state are committed in program order, allowing the processor to recover cleanly from branch mispredictions and exceptions.
* **Register Alias Table (RAT) & Reservation Stations (RS):** Eliminates false data dependencies and allows instructions to issue as soon as their operands are ready.
* **Execution Units:**
* Adder, Multiplier, Divider, Logic, and Branch units operate out-of-order.
* **Load/Store Queue (LSQ):** Executes strictly in-order to safely handle un-aliased memory addresses and Load-After-Store hazards.



## Supported ISA

The simulator supports a tailored 32-bit RISC-V instruction set. It natively ignores blank lines and comments prefixed with `#`.

### Memory Management

* **Allocation Syntax:** `.LABEL: 1 2 3`
* **Instructions:** `lw`, `sw`

### Arithmetic Operations

* **Adder Unit:** `add`, `sub`, `addi`
* **Multiplier Unit:** `mul`
* **Divider Unit:** `div`, `rem` *(Raises precise exceptions on division by zero)*

### Logical Operations

* **Adder Unit:** `slt`, `slti`
* **Logic Unit:** `and`, `or`, `xor`, `andi`, `ori`, `xori`

### Branch & Control Flow

* **Unconditional:** `j`
* **Conditional (Branch Unit):** `beq`, `bne`, `blt`, `ble`

## Build and Execution

A `Makefile` is provided for standardizing compilation and assembly preprocessing.

### 1. Compilation

Compile the core processor code alongside the primary simulator interface file.

```bash
make compile FILE=src/main.cpp
```

*Outputs an executable named `main`.*

### 2. Preprocessing

Run the compiler/preprocessor to translate labels into immediates and format the RISC-V assembly file for the simulator.

```bash
make run FILE=<filename.s>

```

*Modifies the assembly file in-place.*

### 3. Execution

Run the preprocessed assembly code through the simulator.

```bash
./main <filename.s>

```# Out-Of-Order-Processor
