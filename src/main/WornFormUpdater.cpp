#include "WornFormUpdater.h"
#include "DynamicArmorManager.h"

auto WornFormUpdater::GetSingleton() -> WornFormUpdater * {
  static WornFormUpdater singleton{};
  return std::addressof(singleton);
}

void WornFormUpdater::Install() {
  auto eventSource = RE::ScriptEventSourceHolder::GetSingleton();
  if (!eventSource) {
    logger::error(
        "Script event source unavailable; worn form updates disabled"sv);
    return;
  }

  // Guard against double registration if kDataLoaded is delivered again.
  static bool installed = false;
  if (installed) {
    return;
  }
  installed = true;

  eventSource->AddEventSink<RE::TESActorLocationChangeEvent>(GetSingleton());
  eventSource->AddEventSink<RE::TESCombatEvent>(GetSingleton());
  eventSource->AddEventSink<RE::TESFormDeleteEvent>(GetSingleton());
  eventSource->AddEventSink<RE::TESMagicEffectApplyEvent>(GetSingleton());
}

auto WornFormUpdater::ProcessEvent(
    const RE::TESActorLocationChangeEvent *a_event,
    [[maybe_unused]] RE::BSTEventSource<RE::TESActorLocationChangeEvent>
        *a_eventSource) -> RE::BSEventNotifyControl {
  auto actor =
      a_event && a_event->actor ? a_event->actor->As<RE::Actor>() : nullptr;
  if (actor && actor->Is3DLoaded()) {
    Ext::Actor::Update3DSafe(actor);
  }

  return RE::BSEventNotifyControl::kContinue;
}

auto WornFormUpdater::ProcessEvent(
    const RE::TESCombatEvent *a_event,
    [[maybe_unused]] RE::BSTEventSource<RE::TESCombatEvent> *a_eventSource)
    -> RE::BSEventNotifyControl {
  auto *actorRef = a_event ? a_event->actor.get() : nullptr;
  auto *targetRef = a_event ? a_event->targetActor.get() : nullptr;
  auto *actor = actorRef ? actorRef->As<RE::Actor>() : nullptr;
  auto *target = targetRef ? targetRef->As<RE::Actor>() : nullptr;

  auto refreshActor = [](RE::Actor *a_actor) {
    if (!a_actor || !a_actor->Is3DLoaded()) {
      return;
    }

    Ext::Actor::Update3DSafe(a_actor);
  };

  refreshActor(actor);
  if (target != actor) {
    refreshActor(target);
  }

  return RE::BSEventNotifyControl::kContinue;
}

auto WornFormUpdater::ProcessEvent(
    const RE::TESFormDeleteEvent *a_event,
    [[maybe_unused]] RE::BSTEventSource<RE::TESFormDeleteEvent> *a_eventSource)
    -> RE::BSEventNotifyControl {
  if (a_event && a_event->formID != 0) {
    DynamicArmorManager::GetSingleton()->ResetAllVariants(a_event->formID);
  }

  return RE::BSEventNotifyControl::kContinue;
}

auto WornFormUpdater::ProcessEvent(
    const RE::TESMagicEffectApplyEvent *a_event,
    [[maybe_unused]] RE::BSTEventSource<RE::TESMagicEffectApplyEvent>
        *a_eventSource) -> RE::BSEventNotifyControl {
  // Magic effects can be applied to a cleared/unloaded target; the old code
  // dereferenced it unconditionally.
  auto *targetRef = a_event ? a_event->target.get() : nullptr;
  auto *target = targetRef ? targetRef->As<RE::Actor>() : nullptr;
  if (target && target->Is3DLoaded()) {
    Ext::Actor::Update3DSafe(target);
  }

  return RE::BSEventNotifyControl::kContinue;
}
