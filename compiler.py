import sys
def is_word(text):
    if not text:
        return False
    for ch in text:
        if not (ch.isalnum() or ch == '_'):
            return False
    return True
def replace_words(text, mapping):
    out = []
    token = []
    for ch in text:
        if ch.isalnum() or ch == '_':
            token.append(ch)
        else:
            if token:
                word = ''.join(token)
                out.append(str(mapping.get(word, word)))
                token = []
            out.append(ch)
    if token:
        word = ''.join(token)
        out.append(str(mapping.get(word, word)))
    return ''.join(out)
def preprocess(filename):
    with open(filename, 'r') as f:
        lines = f.readlines()
    mem_labels = {}
    mem_data = []
    code_lines = []
    for line in lines:
        stripped = line.strip()
        if '#' in stripped:
            stripped = stripped[:stripped.index('#')].strip()
        if not stripped:
            continue
        if stripped.startswith('.'):
            colon = stripped.find(':')
            if colon > 1:
                label_name = stripped[1:colon].strip()
                if is_word(label_name):
                    data_str = stripped[colon + 1:].strip()
                    mem_labels[label_name] = len(mem_data)
                    if data_str:
                        values = data_str.split()
                        for v in values:
                            mem_data.append(int(v))
                    continue
        code_lines.append(stripped)
    pc_labels = {}
    instructions = []
    pc = 0
    for line in code_lines:
        colon = line.find(':')
        if colon != -1:
            label_name = line[:colon].strip()
            rest = line[colon + 1:].strip()
            if is_word(label_name):
                pc_labels[label_name] = pc
                if rest:
                    instructions.append((pc, rest))
                    pc += 1
                continue
        instructions.append((pc, line))
        pc += 1
    output_lines = []
    if mem_data:
        output_lines.append(".DATA " + " ".join(str(v) for v in mem_data))
    for inst_pc, inst in instructions:
        inst = replace_words(inst, mem_labels)
        parts = inst.replace(',', ' ').split()
        if parts:
            op = parts[0].lower()
            if op in ('beq', 'bne', 'blt', 'ble') and len(parts) >= 4:
                target_label = parts[3]
                if target_label in pc_labels:
                    rel_offset = pc_labels[target_label] - inst_pc
                    parts[3] = str(rel_offset)
                    inst = ' '.join(parts)
            elif op == 'j' and len(parts) >= 2:
                target_label = parts[1]
                if target_label in pc_labels:
                    rel_offset = pc_labels[target_label] - inst_pc
                    parts[1] = str(rel_offset)
                    inst = ' '.join(parts)
        inst = inst.replace(',', ' ')
        inst = ' '.join(inst.split())
        output_lines.append(inst)
    with open(filename, 'w') as f:
        for line in output_lines:
            f.write(line + '\n')
if __name__ == '__main__':
    if len(sys.argv) < 2:
        print("Usage: python3 compiler.py <filename.s>")
        sys.exit(1)
    preprocess(sys.argv[1])