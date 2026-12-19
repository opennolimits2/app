#include "engine/nlvm/nlvm_opcode_text.hpp"

#include "engine/text_format.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::nlvm {

namespace {

constexpr std::uint32_t LAST_NAMED_OPCODE = 0x153;

constexpr std::array<char const*, LAST_NAMED_OPCODE + 1> OPCODE_NAMES = {
    "Nop", "Aconst_null", nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, "Iaload", "Laload",
    "Faload", "Daload", "Aaload", "Baload", "Caload", "Saload",
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, "Iastore", "Lastore", "Fastore", "Dastore", "aastore",
    "Bastore", "Castore", "Sastore", "Pop", "Pop2", "Dup",
    "Dup_x1", "Dup_x2", "Dup2", "Dup2_x1", "Dup2_x2", "Swap",
    "Iadd", "Ladd", "Fadd", "Dadd", "Isub", "Lsub",
    "Fsub", "Dsub", "Imul", "Lmul", "Fmul", "Dmul",
    "Idiv", "ldiv", "Fdiv", "Ddiv", "Irem", "Lrem",
    "Frem", "Drem", "Ineg", "Lneg", "Fneg", "Dneg",
    "Ishl", "Lshl", "Ishr", "Lshr", "Iushr", "Lushr",
    "Iand", "Land", "Ior", "Lor", "Ixor", "Lxor",
    nullptr, "I2l", "I2f", "I2d", "L2i", "L2f",
    "L2d", "F2i", "F2l", "F2d", "D2i", "D2l",
    "D2f", "I2b", "I2c", "I2s", "Lcmp", "Fcmpl",
    "Fcmpg", "Dcmpl", "Dcmpg", nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, "Ireturn", "Lreturn",
    "Freturn", "Dreturn", "Areturn", "Return", nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, "Arraylength", nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, "Iconst", "Lconst",
    "Fconst", "Dconst", "Strconst", "Iload", "Lload", "Fload",
    "Dload", "Aload", "Istore", "Lstore", "Fstore", "Dstore",
    "Astore", "Iinc", "Ifeq", "Ifne", "Iflt", "Ifge",
    "Ifgt", "Ifle", "If_icmpeq", "If_icmpne", "If_icmplt", "If_icmpge",
    "If_icmpgt", "If_icmple", "If_acmpeq", "If_acmpne", "Goto", "Getstatic",
    "Putstatic", "Getfield", "Putfield", "Invokevirtual", "Invokespecial", "Invokestatic",
    "Invokeinterface", "New", "Newarray", "Anewarray", "Checkcast", "Instanceof",
    "Multianewarray", "Ifnull", "Ifnonnull", "Lookupswitch", nullptr, "Tableswitch",
    nullptr, "NativePushObj", "NativeExitVM", "NativeInitVM", "NativeBreakFromProcess", "NativeMathSin",
    "NativeMathCos", "NativeMathTan", "NativeMathSqrt", "NativeMathToRadiens", "NativeMathToDegrees", "NativeMathAcos",
    "NativeMathAsin", "NativeMathAtan", "NativeMathExp", "NativeMathLog", "NativeMathFloor", "NativeMathCeil",
    "NativeMathPow", "NativeMathAtan2", "NativeMathAbsI", "NativeMathAbsF", "NativeMathAbsD", "NativeMathAbsJ",
    "NativeMathMinI", "NativeMathMaxI", "NativeMathMinF", "NativeMathMaxF", "NativeMathMinD", "NativeMathMaxD",
    "NativeMathMinJ", "NativeMathMaxJ", "NativeMathRandom", "Label",
};

}

char const* intermediate_opcode_name(std::uint32_t opcode, std::string* number_text) {
    if (opcode <= LAST_NAMED_OPCODE && OPCODE_NAMES[opcode] != nullptr) {
        return OPCODE_NAMES[opcode];
    }
    if (number_text == nullptr) {
        return "???";
    }
    format_text(*number_text, "%d", static_cast<std::uint64_t>(opcode));
    return number_text->c_str();
}

}
