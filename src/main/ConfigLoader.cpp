#include "ConfigLoader.h"

#include "DynamicArmorManager.h"

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
auto ConfigLoader::RegisterVariantJson(std::string_view a_name,
                                       std::string_view a_variantJson) -> bool {
  try {
    return RegisterVariantJsonImpl(a_name, a_variantJson);
  } catch (const std::exception &e) {
    logger::error("RegisterVariantJson failed: {}"sv, e.what());
  } catch (...) {
    logger::error("RegisterVariantJson failed with unknown exception"sv);
  }
  return false;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
auto ConfigLoader::RegisterVariantJsonImpl(
    std::string_view a_name, std::string_view a_variantJson) -> bool {
  Json::Value root;
  if (!ParseJson(a_variantJson, root) || !root.isObject()) {
    return false;
  }

  auto variantName = std::string(a_name);
  if (variantName.empty() && root["name"].isString()) {
    variantName = root["name"].asString();
  }

  if (variantName.empty()) {
    logger::error("RegisterVariantJson requires a variant name"sv);
    return false;
  }

  ArmorVariant armorVariant{};
  if (!BuildArmorVariant(root, armorVariant)) {
    return false;
  }

  DynamicArmorManager::GetSingleton()->ReplaceArmorVariant(
      variantName, std::move(armorVariant));
  return true;
}

auto ConfigLoader::DeleteVariant(std::string_view a_name) -> bool {
  if (a_name.empty()) {
    return false;
  }

  return DynamicArmorManager::GetSingleton()->DeleteArmorVariant(a_name);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
auto ConfigLoader::SetVariantConditionsJson(
    std::string_view a_variant, std::string_view a_conditionsJson) -> bool {
  try {
    return SetVariantConditionsJsonImpl(a_variant, a_conditionsJson);
  } catch (const std::exception &e) {
    logger::error("SetVariantConditionsJson failed: {}"sv, e.what());
  } catch (...) {
    logger::error("SetVariantConditionsJson failed with unknown exception"sv);
  }
  return false;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
auto ConfigLoader::SetVariantConditionsJsonImpl(
    std::string_view a_variant, std::string_view a_conditionsJson) -> bool {
  if (a_variant.empty()) {
    logger::error("SetVariantConditionsJson requires a variant name"sv);
    return false;
  }

  Json::Value root;
  if (!ParseJson(a_conditionsJson, root)) {
    return false;
  }

  Json::Value conditions;
  Json::Value refs;
  if (!NormalizeConditionsPayload(root, conditions, refs)) {
    return false;
  }

  DynamicArmorManager::GetSingleton()->ClearCondition(a_variant);
  LoadConditions(a_variant, conditions, BuildRefMap(refs));
  return true;
}

void ConfigLoader::LoadConfigs() {
  const auto dataHandler = RE::TESDataHandler::GetSingleton();
  if (!dataHandler) {
    return;
  }

  for (auto &file : dataHandler->files) {
    if (!file) {
      continue;
    }

    auto fileName = fs::path(file->fileName);
    fileName.replace_extension("json"sv);
    auto directory = fs::path("SKSE/Plugins/DynamicArmorVariants");
    auto dynamicArmorFile = directory / fileName;

    // One broken config must not take down the whole load.
    try {
      LoadConfig(dynamicArmorFile);
    } catch (const std::exception &e) {
      logger::error("Failed to load {}: {}"sv, dynamicArmorFile.string(),
                    e.what());
    } catch (...) {
      logger::error("Failed to load {}: unknown exception"sv,
                    dynamicArmorFile.string());
    }
  }
}

void ConfigLoader::LoadConfig(const fs::path &a_path) {
  RE::BSResourceNiBinaryStream fileStream{a_path.string()};

  if (!fileStream.good()) {
    return;
  }

  Json::Value root;
  try {
    fileStream >> root;
  } catch (...) {
    logger::error("Parse errors in file: {}"sv, a_path.filename().string());
  }

  if (!root.isObject()) {
    return;
  }

  const auto fileLabel = a_path.filename().string();

  Json::Value variants = root["variants"];
  if (variants.isArray()) {
    for (auto &variant : variants) {
      if (!variant.isObject() || !variant["name"].isString()) {
        logger::warn("{}: skipping variant without a string name"sv, fileLabel);
        continue;
      }

      auto name = variant["name"].asString();
      if (name.empty()) {
        continue;
      }

      try {
        LoadVariant(name, variant);
      } catch (const std::exception &e) {
        logger::error("{}: failed to load variant {}: {}"sv, fileLabel, name,
                      e.what());
      }
    }
  }

  Json::Value states = root["states"];
  if (states.isArray()) {
    for (auto &state : states) {
      if (!state.isObject() || !state["variant"].isString()) {
        logger::warn("{}: skipping state without a string variant"sv,
                     fileLabel);
        continue;
      }

      auto variant = state["variant"].asString();
      if (variant.empty()) {
        continue;
      }

      try {
        LoadConditions(variant, state["conditions"],
                       BuildRefMap(state["refs"]));
      } catch (const std::exception &e) {
        logger::error("{}: failed to load conditions for {}: {}"sv, fileLabel,
                      variant, e.what());
      }
    }
  }
}

void ConfigLoader::LoadVariant(std::string_view a_name,
                               const Json::Value &a_variant) {
  ArmorVariant armorVariant{};
  if (!BuildArmorVariant(a_variant, armorVariant)) {
    return;
  }

  DynamicArmorManager::GetSingleton()->RegisterArmorVariant(
      a_name, std::move(armorVariant));
}
