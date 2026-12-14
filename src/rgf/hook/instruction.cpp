#include "instruction.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace rgf::hook::internal {

namespace {

enum class Opcode : std::uint8_t {
  Extended = 0x0f,
  Es = 0x26,
  Cs = 0x2e,
  Ss = 0x36,
  Ds = 0x3e,
  CmpAccumulator = 0x3d,
  IncRegister = 0x40,
  RexW = 0x48,
  RexLast = 0x4f,
  PushRegister = 0x50,
  PopLast = 0x5f,
  Movsxd = 0x63,
  Fs = 0x64,
  Gs = 0x65,
  OperandSize = 0x66,
  AddressSize = 0x67,
  PushImmediate = 0x68,
  ImulImmediate = 0x69,
  PushByte = 0x6a,
  ImulByte = 0x6b,
  ShortJo = 0x70,
  ShortJg = 0x7f,
  ArithmeticByte = 0x80,
  ArithmeticImmediate = 0x81,
  ArithmeticSignExtended = 0x83,
  TestRm8 = 0x84,
  Lea = 0x8d,
  PopRm = 0x8f,
  Nop = 0x90,
  Cdq = 0x99,
  PushFlags = 0x9c,
  PopFlags = 0x9d,
  MovFromOffset8 = 0xa0,
  MovToOffset = 0xa3,
  TestAccumulator8 = 0xa8,
  TestAccumulator = 0xa9,
  MovRegister8 = 0xb0,
  MovRegister8Last = 0xb7,
  MovRegister = 0xb8,
  MovRegisterLast = 0xbf,
  ShiftByte8 = 0xc0,
  ShiftByte = 0xc1,
  RetImmediate = 0xc2,
  Ret = 0xc3,
  MovRmByte = 0xc6,
  MovRmImmediate = 0xc7,
  Leave = 0xc9,
  ShiftOne8 = 0xd0,
  ShiftCl = 0xd3,
  Call = 0xe8,
  Jump = 0xe9,
  ShortJump = 0xeb,
  Lock = 0xf0,
  Repne = 0xf2,
  Rep = 0xf3,
  UnaryByte = 0xf6,
  Unary = 0xf7,
  IncDecByte = 0xfe,
  Control = 0xff,
};

enum class ExtendedOpcode : std::uint8_t {
  Movups = 0x10,
  MovhpsStore = 0x17,
  Nop = 0x1f,
  Movaps = 0x28,
  Comiss = 0x2f,
  Cmovo = 0x40,
  Cmovg = 0x4f,
  Andps = 0x54,
  Maxps = 0x5f,
  Movd = 0x6e,
  MovqLoad = 0x6f,
  Movq = 0x7e,
  MovqStore = 0x7f,
  NearJo = 0x80,
  NearJg = 0x8f,
  Seto = 0x90,
  Setg = 0x9f,
  Imul = 0xaf,
  Cmpxchg8 = 0xb0,
  Cmpxchg = 0xb1,
  Movzx8 = 0xb6,
  Movzx = 0xb7,
  Movsx8 = 0xbe,
  Movsx = 0xbf,
};

enum class Width : std::uint8_t {
  None,
  Byte,
  Word,
  Operand,
  Push,
  Register,
  Address,
  Rel8,
  Rel32,
};

enum class Group : std::uint8_t {
  None,
  RegZero,
  Unary8,
  Unary,
  IncDec,
  Control
};

struct Encoding {
  bool modRm{};
  Width width{Width::None};
  Group group{Group::None};
  Flow flow{Flow::Next};
};

struct Prefixes {
  bool operand16{};
  bool addressOverride{};
  bool rexW{};
};

constexpr std::uint8_t kConditionMask{0x0f};
constexpr std::uint8_t kArithmeticFormMask{0x07};
constexpr int kLastArithmeticRegisterForm{3};
constexpr int kArithmeticAlImmediateForm{4};
constexpr int kArithmeticAccumulatorImmediateForm{5};
constexpr std::uint8_t kRexWMask{0x08};
constexpr std::uint8_t kModRmFieldMask{0x07};
constexpr unsigned int kRegShift{3};
constexpr unsigned int kModeShift{6};
constexpr unsigned int kRegisterMode{3};
constexpr unsigned int kDisp8Mode{1};
constexpr unsigned int kDispFullMode{2};
constexpr unsigned int kSibRm{4};
constexpr unsigned int kDisp32Base{5};
constexpr unsigned int kDisp16Base{6};
constexpr unsigned int kNearCall{2};
constexpr unsigned int kNearJump{4};
constexpr unsigned int kPush{6};

class Cursor {
 public:
  explicit Cursor(std::span<const std::uint8_t> bytes) noexcept
      : kBytes_{bytes.first(std::min(bytes.size(), kMaxInstructionSize))} {}

  [[nodiscard]] std::size_t Offset() const noexcept { return offset_; }

  [[nodiscard]] std::optional<std::uint8_t> Read() noexcept {
    if (offset_ == kBytes_.size()) {
      return std::nullopt;
    }
    return kBytes_.subspan(offset_++, 1).front();
  }

  [[nodiscard]] bool Skip(std::size_t size) noexcept {
    if (size > kBytes_.size() - offset_) {
      return false;
    }
    offset_ += size;
    return true;
  }

 private:
  const std::span<const std::uint8_t> kBytes_;
  std::size_t offset_{};
};

[[nodiscard]] bool LegacyPrefix(Opcode opcode, Prefixes& prefixes) noexcept {
  switch (std::to_underlying(opcode)) {
    case std::to_underlying(Opcode::OperandSize):
      prefixes.operand16 = true;
      return true;
    case std::to_underlying(Opcode::AddressSize):
      prefixes.addressOverride = true;
      return true;
    case std::to_underlying(Opcode::Es):
    case std::to_underlying(Opcode::Cs):
    case std::to_underlying(Opcode::Ss):
    case std::to_underlying(Opcode::Ds):
    case std::to_underlying(Opcode::Fs):
    case std::to_underlying(Opcode::Gs):
    case std::to_underlying(Opcode::Lock):
    case std::to_underlying(Opcode::Repne):
    case std::to_underlying(Opcode::Rep):
      return true;
    default:
      return false;
  }
}

[[nodiscard]] std::optional<std::uint8_t> ReadOpcode(
    Cursor& cursor, Prefixes& prefixes) noexcept {
  while (const auto kByte{cursor.Read()}) {
    const auto kOpcode{static_cast<Opcode>(*kByte)};
    if (kHas64BitPointers && kOpcode >= Opcode::IncRegister &&
        kOpcode <= Opcode::RexLast) {
      prefixes.rexW = (*kByte & kRexWMask) != 0;
      continue;
    }
    if (!LegacyPrefix(kOpcode, prefixes)) {
      return kByte;
    }
    prefixes.rexW = false;
  }
  return std::nullopt;
}

[[nodiscard]] std::optional<Encoding> PrimaryGroup(Opcode opcode) noexcept {
  switch (std::to_underlying(opcode)) {
    case std::to_underlying(Opcode::PopRm):
      return Encoding{.modRm = true, .group = Group::RegZero};
    case std::to_underlying(Opcode::MovRmByte):
      return Encoding{
          .modRm = true, .width = Width::Byte, .group = Group::RegZero};
    case std::to_underlying(Opcode::MovRmImmediate):
      return Encoding{
          .modRm = true, .width = Width::Operand, .group = Group::RegZero};
    case std::to_underlying(Opcode::UnaryByte):
      return Encoding{.modRm = true, .group = Group::Unary8};
    case std::to_underlying(Opcode::Unary):
      return Encoding{.modRm = true, .group = Group::Unary};
    case std::to_underlying(Opcode::IncDecByte):
      return Encoding{.modRm = true, .group = Group::IncDec};
    case std::to_underlying(Opcode::Control):
      return Encoding{.modRm = true, .group = Group::Control};
    default:
      return std::nullopt;
  }
}

[[nodiscard]] std::optional<Encoding> PrimarySingle(Opcode opcode) noexcept {
  switch (std::to_underlying(opcode)) {
    case std::to_underlying(Opcode::PushFlags):
    case std::to_underlying(Opcode::PopFlags):
    case std::to_underlying(Opcode::Leave):
      return Encoding{};
    case std::to_underlying(Opcode::Movsxd):
      return Encoding{.modRm = true};
    case std::to_underlying(Opcode::PushByte):
    case std::to_underlying(Opcode::TestAccumulator8):
      return Encoding{.width = Width::Byte};
    case std::to_underlying(Opcode::PushImmediate):
      return Encoding{.width = Width::Push};
    case std::to_underlying(Opcode::TestAccumulator):
      return Encoding{.width = Width::Operand};
    case std::to_underlying(Opcode::ImulByte):
    case std::to_underlying(Opcode::ShiftByte8):
    case std::to_underlying(Opcode::ShiftByte):
    case std::to_underlying(Opcode::ArithmeticByte):
    case std::to_underlying(Opcode::ArithmeticSignExtended):
      return Encoding{.modRm = true, .width = Width::Byte};
    case std::to_underlying(Opcode::ImulImmediate):
    case std::to_underlying(Opcode::ArithmeticImmediate):
      return Encoding{.modRm = true, .width = Width::Operand};
    case std::to_underlying(Opcode::RetImmediate):
      return Encoding{.width = Width::Word, .flow = Flow::Return};
    case std::to_underlying(Opcode::Ret):
      return Encoding{.flow = Flow::Return};
    case std::to_underlying(Opcode::Call):
      return Encoding{.width = Width::Rel32, .flow = Flow::Call};
    case std::to_underlying(Opcode::Jump):
      return Encoding{.width = Width::Rel32, .flow = Flow::Jump};
    case std::to_underlying(Opcode::ShortJump):
      return Encoding{.width = Width::Rel8, .flow = Flow::Jump};
    default:
      return PrimaryGroup(opcode);
  }
}

[[nodiscard]] std::optional<Encoding> PrimaryEncoding(Opcode opcode) noexcept {
  if (opcode <= Opcode::CmpAccumulator) {
    const auto kForm{std::to_underlying(opcode) & kArithmeticFormMask};
    if (kForm <= kLastArithmeticRegisterForm) {
      return Encoding{.modRm = true};
    }
    if (kForm == kArithmeticAlImmediateForm) {
      return Encoding{.width = Width::Byte};
    }
    if (kForm == kArithmeticAccumulatorImmediateForm) {
      return Encoding{.width = Width::Operand};
    }
    return std::nullopt;
  }
  if ((opcode >=
           (kHas64BitPointers ? Opcode::PushRegister : Opcode::IncRegister) &&
       opcode <= Opcode::PopLast) ||
      (opcode >= Opcode::Nop && opcode <= Opcode::Cdq)) {
    return Encoding{};
  }
  if (opcode >= Opcode::ShortJo && opcode <= Opcode::ShortJg) {
    return Encoding{.width = Width::Rel8, .flow = Flow::ConditionalJump};
  }
  if ((opcode >= Opcode::TestRm8 && opcode <= Opcode::Lea) ||
      (opcode >= Opcode::ShiftOne8 && opcode <= Opcode::ShiftCl)) {
    return Encoding{.modRm = true};
  }
  if (opcode >= Opcode::MovFromOffset8 && opcode <= Opcode::MovToOffset) {
    return Encoding{.width = Width::Address};
  }
  if (opcode >= Opcode::MovRegister8 && opcode <= Opcode::MovRegister8Last) {
    return Encoding{.width = Width::Byte};
  }
  if (opcode >= Opcode::MovRegister && opcode <= Opcode::MovRegisterLast) {
    return Encoding{.width = Width::Register};
  }
  return PrimarySingle(opcode);
}

[[nodiscard]] std::optional<Encoding> ExtendedEncoding(
    ExtendedOpcode opcode) noexcept {
  if (opcode >= ExtendedOpcode::NearJo && opcode <= ExtendedOpcode::NearJg) {
    return Encoding{.width = Width::Rel32, .flow = Flow::ConditionalJump};
  }
  if ((opcode >= ExtendedOpcode::Movups &&
       opcode <= ExtendedOpcode::MovhpsStore) ||
      (opcode >= ExtendedOpcode::Movaps && opcode <= ExtendedOpcode::Comiss) ||
      (opcode >= ExtendedOpcode::Cmovo && opcode <= ExtendedOpcode::Cmovg) ||
      (opcode >= ExtendedOpcode::Andps && opcode <= ExtendedOpcode::Maxps) ||
      (opcode >= ExtendedOpcode::Seto && opcode <= ExtendedOpcode::Setg)) {
    return Encoding{.modRm = true};
  }
  switch (std::to_underlying(opcode)) {
    case std::to_underlying(ExtendedOpcode::Nop):
      return Encoding{.modRm = true, .group = Group::RegZero};
    case std::to_underlying(ExtendedOpcode::Movd):
    case std::to_underlying(ExtendedOpcode::MovqLoad):
    case std::to_underlying(ExtendedOpcode::Movq):
    case std::to_underlying(ExtendedOpcode::MovqStore):
    case std::to_underlying(ExtendedOpcode::Imul):
    case std::to_underlying(ExtendedOpcode::Cmpxchg8):
    case std::to_underlying(ExtendedOpcode::Cmpxchg):
    case std::to_underlying(ExtendedOpcode::Movzx8):
    case std::to_underlying(ExtendedOpcode::Movzx):
    case std::to_underlying(ExtendedOpcode::Movsx8):
    case std::to_underlying(ExtendedOpcode::Movsx):
      return Encoding{.modRm = true};
    default:
      return std::nullopt;
  }
}

[[nodiscard]] bool DecodeGroup(Encoding& encoding, unsigned int reg) noexcept {
  switch (encoding.group) {
    case Group::RegZero:
      return reg == 0;
    case Group::Unary:
    case Group::Unary8:
      if (reg == 0) {
        encoding.width =
            encoding.group == Group::Unary8 ? Width::Byte : Width::Operand;
      }
      return reg != 1;
    case Group::IncDec:
      return reg <= 1;
    case Group::Control:
      if (reg == kNearCall) {
        encoding.flow = Flow::Call;
        return true;
      }
      if (reg == kNearJump) {
        encoding.flow = Flow::Jump;
        return true;
      }
      return reg <= 1 || reg == kPush;
    case Group::None:
      return true;
    default:
      return false;
  }
}

[[nodiscard]] bool ReadAddress(Cursor& cursor, Prefixes prefixes,
                               std::uint8_t modRm,
                               Instruction& instruction) noexcept {
  const auto kMode{static_cast<unsigned int>(modRm >> kModeShift)};
  const auto kRm{static_cast<unsigned int>(modRm & kModRmFieldMask)};
  if (kMode == kRegisterMode) {
    return true;
  }
  const bool kAddress16{!kHas64BitPointers && prefixes.addressOverride};
  const auto kSib{kRm == kSibRm && !kAddress16 ? cursor.Read()
                                               : std::optional{modRm}};
  if (!kSib) {
    return false;
  }
  if (kMode == kDisp8Mode) {
    return cursor.Skip(sizeof(std::uint8_t));
  }
  const auto kBase{static_cast<unsigned int>(*kSib & kModRmFieldMask)};
  if (kMode != kDispFullMode &&
      kBase != (kAddress16 ? kDisp16Base : kDisp32Base)) {
    return true;
  }
  if (kHas64BitPointers && kMode == 0 && kRm == kDisp32Base) {
    if (prefixes.addressOverride) {
      return false;
    }
    instruction.displacement = Displacement{.offset = cursor.Offset(),
                                            .size = sizeof(std::int32_t),
                                            .ripRelative = true};
  }
  return cursor.Skip(kAddress16 ? sizeof(std::int16_t) : sizeof(std::int32_t));
}

[[nodiscard]] std::size_t ImmediateSize(Width width, Prefixes prefixes) {
  const auto kOperand{prefixes.operand16 && !prefixes.rexW
                          ? sizeof(std::uint16_t)
                          : sizeof(std::uint32_t)};
  switch (width) {
    case Width::Byte:
    case Width::Rel8:
      return sizeof(std::uint8_t);
    case Width::Word:
      return sizeof(std::uint16_t);
    case Width::Operand:
      return kOperand;
    case Width::Push:
      return prefixes.operand16 ? sizeof(std::uint16_t) : sizeof(std::uint32_t);
    case Width::Register:
      return prefixes.rexW ? sizeof(std::uint64_t) : kOperand;
    case Width::Address:
      if (kHas64BitPointers) {
        return prefixes.addressOverride ? sizeof(std::uint32_t)
                                        : sizeof(std::uint64_t);
      }
      return prefixes.addressOverride ? sizeof(std::uint16_t)
                                      : sizeof(std::uint32_t);
    case Width::Rel32:
      return sizeof(std::uint32_t);
    case Width::None:
    default:
      return 0;
  }
}

}  // namespace

std::optional<Instruction> DecodeInstruction(
    std::span<const std::uint8_t> bytes) noexcept {
  Cursor cursor{bytes};
  Prefixes prefixes{};
  auto opcode{ReadOpcode(cursor, prefixes)};
  if (!opcode) {
    return std::nullopt;
  }
  const bool kPrefixed{cursor.Offset() > 1};
  const auto kPrimary{static_cast<Opcode>(*opcode)};
  const bool kExtended{kPrimary == Opcode::Extended};
  if (kExtended) {
    opcode = cursor.Read();
    if (!opcode) {
      return std::nullopt;
    }
  }
  auto encoding{kExtended
                    ? ExtendedEncoding(static_cast<ExtendedOpcode>(*opcode))
                    : PrimaryEncoding(kPrimary)};
  if (!encoding) {
    return std::nullopt;
  }
  Instruction instruction{};
  if (encoding->modRm) {
    const auto kModRm{cursor.Read()};
    if (!kModRm ||
        !DecodeGroup(*encoding,
                     (static_cast<unsigned int>(*kModRm) >> kRegShift) &
                         kModRmFieldMask) ||
        !ReadAddress(cursor, prefixes, *kModRm, instruction)) {
      return std::nullopt;
    }
  }
  const auto kSize{ImmediateSize(encoding->width, prefixes)};
  if (encoding->width == Width::Rel8 || encoding->width == Width::Rel32) {
    if (kPrefixed) {
      return std::nullopt;
    }
    instruction.displacement =
        Displacement{.offset = cursor.Offset(), .size = kSize};
    instruction.condition = static_cast<std::uint8_t>(*opcode & kConditionMask);
  }
  if (!cursor.Skip(kSize)) {
    return std::nullopt;
  }
  instruction.size = cursor.Offset();
  instruction.flow = encoding->flow;
  return instruction;
}

}  // namespace rgf::hook::internal
