#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */
    if (cpu->icode == I_HALT && cpu->ifun == 0){
        cpu->stat = HLT;
        return;
    }
    if ((cpu->icode == I_NOP || cpu->icode == I_RET) && cpu->ifun == 0){
        cpu->valP = cpu->pc + 1;
        return;
    }
    if (cpu->icode == I_IRMOVQ && cpu->ifun == 0){
        uint64_t reg_byte = read_mem(cpu, cpu->pc + 1, 1);
        if (cpu->stat != AOK) return;

        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);
        if(cpu->rA != RNONE || cpu->rB == RNONE){
            cpu->stat = INS;
            return;
        }  

        cpu->valC = read_mem(cpu, cpu->pc + 2, 8);
        if(cpu->stat != AOK) return;

        cpu->valP = cpu->pc + 10;
        return;
    }
    if ((cpu->icode == I_ALU && cpu->ifun <= 3) || (cpu->icode == I_RRMOVQ && cpu->ifun <= 6)){
        uint64_t reg_byte = read_mem(cpu, cpu->pc + 1, 1);
        if(cpu->stat != AOK) return;

        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);
        if(cpu->rA == RNONE || cpu->rB == RNONE){
            cpu->stat = INS;
            return;
        }
        cpu->valP = cpu->pc + 2;
        return;
    }
    if ((cpu->icode == I_RMMOVQ || cpu->icode == I_MRMOVQ) && cpu->ifun == 0){
        uint64_t reg_byte = read_mem(cpu, cpu->pc + 1,1);
        if(cpu->stat != AOK) return;

        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);
        if(cpu->rA == RNONE || cpu->rB == RNONE){
            cpu->stat = INS;
            return;
        }
        
        cpu->valC = read_mem(cpu, cpu->pc + 2, 8);
        if(cpu->stat != AOK) return;
        cpu->valP = cpu->pc + 10;   
        return;
    }
    if ((cpu->icode == I_JMP && cpu->ifun <= 6) || (cpu->icode == I_CALL && cpu->ifun == 0)){
        cpu->valC = read_mem(cpu, cpu->pc + 1, 8);
        if(cpu->stat != AOK) return;
        cpu->valP = cpu->pc + 9;
        return;
    }
    if ((cpu->icode == I_PUSHQ || cpu->icode == I_POPQ) && cpu->ifun == 0){
        uint64_t reg_byte = read_mem(cpu, cpu->pc + 1, 1);
        if (cpu->stat != AOK){
            return;
        }

        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);
        if(cpu->rA == RNONE || cpu->rB != RNONE){
            cpu->stat = INS;
            return;
        }
        cpu->valP = cpu->pc + 2;
        return;
    }
    cpu->stat = INS;
}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的值写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */
    if (cpu->icode == I_ALU || cpu->icode == I_RMMOVQ || cpu->icode == I_RRMOVQ){
        cpu->valA = cpu->reg[cpu->rA];
        cpu->valB = cpu->reg[cpu->rB];
    }else if(cpu->icode == I_MRMOVQ){
        cpu->valB = cpu->reg[cpu->rB];
    }else if(cpu->icode == I_PUSHQ){
        cpu->valA = cpu->reg[cpu->rA];
        cpu->valB = cpu->reg[RSP];
    }else if(cpu->icode == I_POPQ || cpu->icode == I_RET){
        cpu->valA = cpu->reg[RSP];
        cpu->valB = cpu->reg[RSP];
    }else if(cpu->icode == I_CALL){
        cpu->valB = cpu->reg[RSP];
    }
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
    cpu->valE = 0;
    cpu->cnd = 0;
    if (cpu->icode == I_IRMOVQ){
        cpu->valE = cpu->valC;
        return;
    }
    if (cpu->icode == I_RMMOVQ || cpu->icode == I_MRMOVQ){
        cpu->valE = cpu->valB + cpu->valC;
        return;
    }
    if (cpu->icode == I_ALU && cpu->ifun <= 3){
        if(cpu->ifun == 0){
            cpu->valE = cpu->valA + cpu->valB;
        }else if(cpu->ifun == 1){
            cpu->valE = cpu->valB - cpu->valA;
        }else if(cpu->ifun == 2){
            cpu->valE = cpu->valB & cpu->valA;
        }else if(cpu->ifun == 3){
            cpu->valE = cpu->valB ^ cpu->valA;
        }
        cpu->zf = (cpu->valE == 0);
        cpu->sf = (int)(cpu->valE >> 63);
        int signA = (int)(cpu->valA >> 63);
        int signB = (int)(cpu->valB >> 63);
        if(cpu->ifun == 0){
            cpu->of = ((signA == signB) && (signA != cpu->sf));
        }else if(cpu->ifun == 1){
            cpu->of = ((signA != signB) && (signB != cpu->sf));
        }else if(cpu->ifun == 2 || cpu->ifun == 3){
            cpu->of = 0;
        }
    }
    if (cpu->icode == I_RRMOVQ){
        cpu->valE = cpu->valA;
        cpu->cnd = check_cond(cpu, cpu->ifun);
        return;
    }
    if (cpu->icode == I_JMP){
        cpu->cnd = check_cond(cpu, cpu->ifun);
    }
    if (cpu->icode == I_PUSHQ || cpu->icode == I_CALL){
        cpu->valE = cpu->valB - 8;
    }
    if (cpu->icode == I_POPQ || cpu->icode == I_RET){
        cpu->valE = cpu->valB + 8;
    }
}

void memory_stage(CPU *cpu)
{
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */
    cpu->valM = 0;
    if (cpu->icode == I_RMMOVQ || cpu->icode == I_PUSHQ){
        write_mem(cpu, cpu->valE, 8, cpu->valA);
    }else if(cpu->icode == I_MRMOVQ){
        cpu->valM = read_mem(cpu, cpu->valE, 8);
    }else if(cpu->icode == I_POPQ || cpu->icode == I_RET){
        cpu->valM = read_mem(cpu, cpu->valA, 8);
    }else if(cpu->icode == I_CALL){
        write_mem(cpu, cpu->valE, 8, cpu->valP);
    }
}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    if(cpu->icode == I_IRMOVQ || cpu->icode == I_ALU || (cpu->icode == I_RRMOVQ && cpu->cnd)){
        cpu->reg[cpu->rB] = cpu->valE;
        return;
    }else if(cpu->icode == I_MRMOVQ){
        cpu->reg[cpu->rA] = cpu->valM;
    }else if(cpu->icode == I_PUSHQ || cpu->icode == I_CALL){
        cpu->reg[RSP] = cpu->valE;
    }else if(cpu->icode == I_POPQ){
        cpu->reg[RSP] = cpu->valE;
        cpu->reg[cpu->rA] = cpu->valM;
    }else if(cpu->icode == I_RET){
        cpu->reg[RSP] = cpu->valE;
    }
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、条件跳转、ret 或顺序执行选择下一条指令的地址。 */
    if ((cpu->icode == I_JMP && cpu->cnd) || cpu->icode == I_CALL){
        cpu->pc = cpu->valC;
    }else if(cpu->icode == I_RET){
        cpu->pc = cpu->valM;
    }else{
        cpu->pc = cpu->valP;
    }
}
