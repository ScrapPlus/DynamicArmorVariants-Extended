#include "DynamicArmorManager.h"
#include "DynamicArmorManager.Internal.h"
#include "Json.h"

#include <mutex>

void DynamicArmorManager::Serialize(SKSE::SerializationInterface *a_skse) {
  if (!a_skse) {
    return;
  }

  const auto &state = *state_;
  std::shared_lock lock(state.mutex);
  Json::StreamWriterBuilder builder;
  builder["commentStyle"] = "None";
  builder["indentation"] = "";

  const auto writer =
      std::unique_ptr<Json::StreamWriter>(builder.newStreamWriter());
  Json::OStringStream ss;
  Json::Value value;

  Json::Value variantOverrides;
  for (auto &[formID, variantMap] : state.variantOverrides) {
    Json::Value variantOverride;

    Json::Value variants;
    std::vector<std::pair<std::string, std::uint64_t>> orderedVariants;
    orderedVariants.reserve(variantMap.size());
    for (const auto &[variant, sequence] : variantMap) {
      orderedVariants.emplace_back(variant, sequence);
    }
    std::ranges::sort(orderedVariants, {},
                      &std::pair<std::string, std::uint64_t>::second);

    for (const auto &[variant, _] : orderedVariants) {
      variants.append(variant);
    }

    variantOverride["actor"] = formID;
    variantOverride["variants"] = variants;
    variantOverrides.append(variantOverride);
  }

  value["overrides"] = variantOverrides;

  writer->write(value, std::addressof(ss));
  auto str = ss.str();

  if (!a_skse->WriteRecord(
          dave::detail::DynamicArmorManagerState::SerializationType,
          dave::detail::DynamicArmorManagerState::SerializationVersion,
          str.data(), static_cast<std::uint32_t>(str.size()))) {
    logger::error("Failed to write variant override record"sv);
  }
}

namespace {
// Upper bound on a single record to avoid allocating absurd buffers from a
// corrupted co-save.
constexpr std::uint32_t kMaxRecordLength = 64u * 1024u * 1024u;

void DeserializeOverridesRecord(dave::detail::DynamicArmorManagerState &a_state,
                                SKSE::SerializationInterface *a_skse,
                                const std::uint32_t a_length) {
  if (a_length == 0 || a_length > kMaxRecordLength) {
    logger::error("Serialized override record has invalid length {}"sv,
                  a_length);
    return;
  }

  std::vector<char> buffer(a_length);
  const auto read = a_skse->ReadRecordData(buffer.data(), a_length);
  if (read != a_length) {
    logger::error("Serialized override record truncated ({} of {} bytes)"sv,
                  read, a_length);
    return;
  }

  Json::CharReaderBuilder builder;
  const auto reader =
      std::unique_ptr<Json::CharReader>(builder.newCharReader());

  Json::Value value;
  std::string errs;
  if (!reader->parse(buffer.data(), buffer.data() + buffer.size(),
                     std::addressof(value), std::addressof(errs)) ||
      !value.isObject()) {
    logger::error("Failed to parse serialized data: {}"sv, errs);
    return;
  }

  const auto &variantOverrides = value["overrides"];
  if (!variantOverrides.isArray()) {
    logger::error("Failed to parse serialized data: missing overrides"sv);
    return;
  }

  for (const auto &variantOverride : variantOverrides) {
    if (!variantOverride.isObject()) {
      continue;
    }

    const auto &actorValue = variantOverride["actor"];
    const auto &variants = variantOverride["variants"];
    if (!actorValue.isUInt() || !variants.isArray()) {
      continue;
    }

    // ResolveFormID fails when the owning plugin was removed; the old code
    // then used an uninitialized form ID.
    RE::FormID formID = 0;
    if (!a_skse->ResolveFormID(actorValue.asUInt(), formID) || formID == 0) {
      continue;
    }

    std::unordered_map<std::string, std::uint64_t> variantMap;
    for (const auto &variant : variants) {
      if (!variant.isString()) {
        continue;
      }

      auto name = variant.asString();
      if (name.empty()) {
        continue;
      }

      variantMap.insert_or_assign(std::move(name),
                                  a_state.nextOverrideSequence++);
    }

    if (!variantMap.empty()) {
      a_state.variantOverrides.insert_or_assign(formID, std::move(variantMap));
    }
  }
}
} // namespace

void DynamicArmorManager::Deserialize(SKSE::SerializationInterface *a_skse) {
  auto &state = *state_;
  std::unique_lock lock(state.mutex);
  dave::detail::ClearArmorAddonResolutionCache(state);
  state.variantOverrides.clear();
  state.nextOverrideSequence = 1;

  if (!a_skse) {
    return;
  }

  std::uint32_t type = 0;
  std::uint32_t version = 0;
  std::uint32_t length = 0;
  while (a_skse->GetNextRecordInfo(type, version, length)) {
    if (type != dave::detail::DynamicArmorManagerState::SerializationType) {
      logger::warn("Skipping unknown serialization record {:08X}"sv, type);
      continue;
    }

    if (version !=
        dave::detail::DynamicArmorManagerState::SerializationVersion) {
      logger::info("Cannot deserialize record data from version {}"sv, version);
      continue;
    }

    try {
      DeserializeOverridesRecord(state, a_skse, length);
    } catch (const std::exception &e) {
      logger::error("Exception while loading serialized overrides: {}"sv,
                    e.what());
    } catch (...) {
      logger::error("Unknown exception while loading serialized overrides"sv);
    }
  }
}

void DynamicArmorManager::Revert() {
  auto &state = *state_;
  std::unique_lock lock(state.mutex);
  dave::detail::ClearArmorAddonResolutionCache(state);
  state.variantOverrides.clear();
  state.nextOverrideSequence = 1;
}
