#pragma once

namespace Papyrus {
namespace DynamicArmor {
using VM = RE::BSScript::IVirtualMachine;
using StackID = RE::VMStackID;

auto GetAPIVersion(RE::StaticFunctionTag *) -> std::int32_t;

auto GetVariants(VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *,
                 RE::TESObjectARMO *a_armor) -> std::vector<std::string>;

auto GetEquippedArmorsWithVariants(VM *a_vm, StackID a_stackID,
                                   RE::StaticFunctionTag *, RE::Actor *a_actor)
    -> std::vector<RE::TESObjectARMO *>;

auto GetDisplayName(RE::StaticFunctionTag *, std::string a_variant)
    -> std::string;

void ApplyVariant(VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *,
                  RE::Actor *a_actor, std::string a_variant);

void ResetVariant(VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *,
                  RE::Actor *a_actor, RE::TESObjectARMO *a_armor);

void ResetAllVariants(VM *a_vm, StackID a_stackID, RE::StaticFunctionTag *,
                      RE::Actor *a_actor);

bool RegisterFuncs(RE::BSScript::IVirtualMachine *a_vm);
} // namespace DynamicArmor
} // namespace Papyrus
