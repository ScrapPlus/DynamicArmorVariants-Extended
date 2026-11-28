#include "DynamicArmor.h"
#include "main/DynamicArmorManager.h"
#include "main/LogUtil.h"

#include <format>

#define REGISTER(a_vm, a_function)                                             \
  a_vm->RegisterFunction(#a_function##sv, "DynamicArmor"sv, &(a_function))

namespace Papyrus {
namespace {
// Rejects a None argument from Papyrus. Logs to the DAV log and writes a
// Papyrus stack trace (Papyrus.0.log) so the offending caller script can be
// identified, instead of letting the null reach native code.
auto RejectNone(DynamicArmor::VM *a_vm, DynamicArmor::StackID a_stackID,
                std::string_view a_function,
                std::string_view a_argument) -> void {
  const auto message = std::format("DynamicArmor.{}: {} is None, call ignored",
                                   a_function, a_argument);
  logger::warn("{}"sv, message);
  if (a_vm) {
    a_vm->TraceStack(message.c_str(), a_stackID,
                     DynamicArmor::VM::Severity::kWarning);
  }
}

auto IsUsableActor(const RE::Actor *a_actor) -> bool {
  return a_actor && !a_actor->IsDeleted();
}

auto IsUsableArmor(const RE::TESObjectARMO *a_armor) -> bool {
  return a_armor && !a_armor->IsDeleted();
}
} // namespace

auto DynamicArmor::GetAPIVersion(RE::StaticFunctionTag *) -> std::int32_t {
  DAV_LOG_DEBUG_LAZY("DAVE API papyrus: GetAPIVersion()"sv);
  return 1;
}

auto DynamicArmor::GetVariants(
    VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *,
    RE::TESObjectARMO *a_armor) -> std::vector<std::string> {
  DAV_LOG_DEBUG_LAZY("DAVE API papyrus: GetVariants(armor={})"sv,
                     LogUtil::DescribeArmor(a_armor));
  if (!IsUsableArmor(a_armor)) {
    RejectNone(a_vm, a_stackID, "GetVariants"sv, "akArmor"sv);
    return {};
  }

  return DynamicArmorManager::GetSingleton()->GetVariants(a_armor);
}

auto DynamicArmor::GetEquippedArmorsWithVariants(
    VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *,
    RE::Actor *a_actor) -> std::vector<RE::TESObjectARMO *> {
  DAV_LOG_DEBUG_LAZY(
      "DAVE API papyrus: GetEquippedArmorsWithVariants(actor={})"sv,
      LogUtil::DescribeActor(a_actor));
  if (!IsUsableActor(a_actor)) {
    RejectNone(a_vm, a_stackID, "GetEquippedArmorsWithVariants"sv, "akActor"sv);
    return {};
  }

  return DynamicArmorManager::GetSingleton()->GetEquippedArmorsWithVariants(
      a_actor);
}

auto DynamicArmor::GetDisplayName(RE::StaticFunctionTag *,
                                  std::string a_variant) -> std::string { // NOLINT(performance-unnecessary-value-param)
  DAV_LOG_DEBUG_LAZY("DAVE API papyrus: GetDisplayName(variant={})"sv,
                     LogUtil::DescribeStringArg(a_variant));
  if (a_variant.empty()) {
    return ""s;
  }

  return DynamicArmorManager::GetSingleton()->GetDisplayName(a_variant);
}

void DynamicArmor::ApplyVariant(
    VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *, RE::Actor *a_actor,
    std::string a_variant) { // NOLINT(performance-unnecessary-value-param)
  DAV_LOG_DEBUG_LAZY("DAVE API papyrus: ApplyVariant(actor={}, variant={})"sv,
                     LogUtil::DescribeActor(a_actor),
                     LogUtil::DescribeStringArg(a_variant));
  if (!IsUsableActor(a_actor)) {
    RejectNone(a_vm, a_stackID, "ApplyVariant"sv, "akActor"sv);
    return;
  }

  if (a_variant.empty()) {
    return;
  }

  DynamicArmorManager::GetSingleton()->ApplyVariant(a_actor, a_variant);
}

void DynamicArmor::ResetVariant(VM *a_vm, StackID a_stackID,
                                RE::StaticFunctionTag *, RE::Actor *a_actor,
                                RE::TESObjectARMO *a_armor) {
  DAV_LOG_DEBUG_LAZY("DAVE API papyrus: ResetVariant(actor={}, armor={})"sv,
                     LogUtil::DescribeActor(a_actor),
                     LogUtil::DescribeArmor(a_armor));
  if (!IsUsableActor(a_actor)) {
    RejectNone(a_vm, a_stackID, "ResetVariant"sv, "akActor"sv);
    return;
  }

  if (!IsUsableArmor(a_armor)) {
    RejectNone(a_vm, a_stackID, "ResetVariant"sv, "akArmor"sv);
    return;
  }

  DynamicArmorManager::GetSingleton()->ResetVariant(a_actor, a_armor);
}

void DynamicArmor::ResetAllVariants(VM *a_vm, StackID a_stackID,
                                    RE::StaticFunctionTag *,
                                    RE::Actor *a_actor) {
  DAV_LOG_DEBUG_LAZY("DAVE API papyrus: ResetAllVariants(actor={})"sv,
                     LogUtil::DescribeActor(a_actor));
  if (!IsUsableActor(a_actor)) {
    RejectNone(a_vm, a_stackID, "ResetAllVariants"sv, "akActor"sv);
    return;
  }

  DynamicArmorManager::GetSingleton()->ResetAllVariants(a_actor);
}

bool DynamicArmor::RegisterFuncs(RE::BSScript::IVirtualMachine *a_vm) {
  if (!a_vm) {
    logger::error("Papyrus VM unavailable; DynamicArmor natives not bound"sv);
    return false;
  }

  REGISTER(a_vm, GetAPIVersion);
  REGISTER(a_vm, GetVariants);
  REGISTER(a_vm, GetEquippedArmorsWithVariants);
  REGISTER(a_vm, GetDisplayName);
  REGISTER(a_vm, ApplyVariant);
  REGISTER(a_vm, ResetVariant);
  REGISTER(a_vm, ResetAllVariants);

  return true;
}
} // namespace Papyrus
