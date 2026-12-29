#include "playlist_whitelist.hpp"

#include "UnityEngine/AsyncOperation.hpp"
#include "UnityEngine/Networking/UnityWebRequest.hpp"
#include "UnityEngine/Networking/DownloadHandler.hpp"
#include "System/Action_1.hpp"
#include "custom-types/delegate.hpp"
#include "UnityEngine/Networking/UnityWebRequestAsyncOperation.hpp"
#include "beatsaber-hook/rapidjson/include/rapidjson/document.h"

#include <android/log.h>
#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <unordered_set>

namespace {
constexpr char const* kPlaylistURL =
    "https://api.beatsaver.com/playlists/id/1001998/download";
constexpr size_t kMaxResponseBytes = 8 * 1024 * 1024;

enum class LoadState { NotStarted, Loading, Ready, Unavailable };
LoadState state = LoadState::NotStarted;
std::unordered_set<std::string> whitelistedHashes;
void (*onChangedCallback)() = nullptr;

void Notify() {
  if (onChangedCallback) onChangedCallback();
}

bool ValidHash(std::string const& hash) {
  return hash.size() == 40 &&
         std::all_of(hash.begin(), hash.end(), [](unsigned char c) {
           return std::isxdigit(c) != 0;
         });
}

std::string Lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

void Unavailable(char const* reason) {
  whitelistedHashes.clear(); // Fail closed: never trust stale/partial data.
  state = LoadState::Unavailable;
  __android_log_print(ANDROID_LOG_WARN, "Transparency",
                      "MAP_WHITELIST unavailable (%s); default map policy retained", reason);
  Notify();
}

void ParsePlaylist(std::string const& json) {
  if (json.size() > kMaxResponseBytes) {
    Unavailable("oversized response");
    return;
  }
  rapidjson::Document doc;
  doc.Parse(json.c_str());
  if (doc.HasParseError() || !doc.IsObject() ||
      !doc.HasMember("songs") || !doc["songs"].IsArray()) {
    Unavailable("invalid BeatSaver .bplist JSON");
    return;
  }

  std::unordered_set<std::string> hashes;
  unsigned skipped = 0;
  for (auto const& song : doc["songs"].GetArray()) {
    if (!song.IsObject() || !song.HasMember("hash") || !song["hash"].IsString()) {
      ++skipped;
      continue;
    }
    auto hash = Lower(song["hash"].GetString());
    if (!ValidHash(hash)) {
      ++skipped;
      continue;
    }
    hashes.insert(std::move(hash));
  }

  // An invalid entry is not grounds to trust it, but valid entries remain usable.
  whitelistedHashes = std::move(hashes);
  state = LoadState::Ready;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "MAP_WHITELIST loaded playlist=1001998 maps=%zu skipped=%u",
                      whitelistedHashes.size(), skipped);
  Notify();
}

void ReadResponse(UnityEngine::Networking::UnityWebRequest* request) {
  using Request = UnityEngine::Networking::UnityWebRequest;
  if (request->get_result() != Request::Result::Success ||
      request->get_responseCode() != 200) {
    __android_log_print(ANDROID_LOG_WARN, "Transparency",
        "MAP_WHITELIST HTTP/result failure code=%lld result=%d",
        static_cast<long long>(request->get_responseCode()),
        static_cast<int>(request->get_result()));
    Unavailable("HTTP / connection error");
    return;
  }
  auto* handler = request->get_downloadHandler();
  if (!handler) {
    Unavailable("missing download handler");
    return;
  }
  ParsePlaylist(static_cast<std::string>(handler->get_text()));
}

// Unity owns the operation and its request until this completion callback.
// Resolve the request from the event argument so no managed pointer escapes.
void OnPlaylistDownloaded(UnityEngine::AsyncOperation* operation) {
  using Download = UnityEngine::Networking::UnityWebRequestAsyncOperation;
  auto* request = static_cast<Download*>(operation)->get_webRequest();
  if (!request) {
    Unavailable("missing completed request");
    return;
  }
  try {
    ReadResponse(request);
  } catch (...) {
    Unavailable("response handling exception");
  }
  request->Dispose();
}
} // namespace

namespace PlaylistWhitelist {
void StartOnce(void (*onChanged)()) {
  onChangedCallback = onChanged;
  if (state != LoadState::NotStarted) return;
  state = LoadState::Loading;
  Notify();
  try {
    auto* request = UnityEngine::Networking::UnityWebRequest::Get(::StringW(kPlaylistURL));
    if (!request) {
      Unavailable("request allocation failed");
      return;
    }
    request->set_timeout(15);
    auto* operation = request->SendWebRequest();
    if (!operation) {
      request->Dispose();
      Unavailable("request start failed");
      return;
    }
    using Action = System::Action_1<UnityEngine::AsyncOperation*>;
    operation->add_completed(custom_types::MakeDelegate<Action*>(
        std::function<void(UnityEngine::AsyncOperation*)>(OnPlaylistDownloaded)));
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "MAP_WHITELIST startup fetch requested (one HTTPS request)");
  } catch (...) {
    Unavailable("request setup exception");
  }
}

bool ContainsLevelId(std::string const& levelId) {
  if (state != LoadState::Ready) return false;
  // Quest SongCore custom level IDs are custom_level_<40 hex digit SHA-1>.
  // Requiring the exact version hash avoids whitelist leakage to reuploads.
  constexpr char prefix[] = "custom_level_";
  auto id = Lower(levelId);
  if (id.rfind(prefix, 0) != 0) return false;
  auto hash = id.substr(sizeof(prefix) - 1);
  return ValidHash(hash) && whitelistedHashes.contains(hash);
}

std::string Status() {
  switch (state) {
  case LoadState::NotStarted: return "BeatSaver whitelist: pending startup";
  case LoadState::Loading: return "BeatSaver whitelist: loading";
  case LoadState::Ready:
    return "BeatSaver whitelist: " + std::to_string(whitelistedHashes.size()) +
           " maps loaded";
  case LoadState::Unavailable:
    return "BeatSaver whitelist: unavailable (normal protection active)";
  }
  return "BeatSaver whitelist: unavailable";
}
} // namespace PlaylistWhitelist
