// Made by quicktype from spec/ugi.types.schema.json with tools/generate.sh. Do not edit.
// The sections named here are those of spec/ugi.md.

#pragma once

#include <nlohmann/json.hpp>
#include <ugi/types.hpp>

namespace ugi {
using nlohmann::json;

#ifndef NLOHMANN_UNTYPED_ugi_HELPER
#define NLOHMANN_UNTYPED_ugi_HELPER
inline json get_untyped(const json& j, const char* property) {
  if (j.find(property) != j.end()) {
    return j.at(property).get<json>();
  }
  return json();
}

inline json get_untyped(const json& j, std::string property) {
  return get_untyped(j, property.data());
}
#endif

#ifndef NLOHMANN_OPTIONAL_ugi_HELPER
#define NLOHMANN_OPTIONAL_ugi_HELPER
template <typename T>
inline std::shared_ptr<T> get_heap_optional(const json& j, const char* property) {
  auto it = j.find(property);
  if (it != j.end() && !it->is_null()) {
    return j.at(property).get<std::shared_ptr<T>>();
  }
  return std::shared_ptr<T>();
}

template <typename T>
inline std::shared_ptr<T> get_heap_optional(const json& j, std::string property) {
  return get_heap_optional<T>(j, property.data());
}
template <typename T>
inline std::optional<T> get_stack_optional(const json& j, const char* property) {
  auto it = j.find(property);
  if (it != j.end() && !it->is_null()) {
    return j.at(property).get<std::optional<T>>();
  }
  return std::optional<T>();
}

template <typename T>
inline std::optional<T> get_stack_optional(const json& j, std::string property) {
  return get_stack_optional<T>(j, property.data());
}
#endif
}  // namespace ugi

#ifndef NLOHMANN_OPT_HELPER
#define NLOHMANN_OPT_HELPER
namespace nlohmann {
template <typename T>
struct adl_serializer<std::shared_ptr<T>> {
  static void to_json(json& j, const std::shared_ptr<T>& opt) {
    if (!opt) {
      j = nullptr;
    } else {
      j = *opt;
    }
  }

  static std::shared_ptr<T> from_json(const json& j) {
    if (j.is_null()) {
      return std::make_shared<T>();
    } else {
      return std::make_shared<T>(j.get<T>());
    }
  }
};
template <typename T>
struct adl_serializer<std::optional<T>> {
  static void to_json(json& j, const std::optional<T>& opt) {
    if (!opt) {
      j = nullptr;
    } else {
      j = *opt;
    }
  }

  static std::optional<T> from_json(const json& j) {
    if (j.is_null()) {
      return std::make_optional<T>();
    } else {
      return std::make_optional<T>(j.get<T>());
    }
  }
};
}  // namespace nlohmann
#endif

namespace ugi {
void from_json(const json& j, Status& x);
void to_json(json& j, const Status& x);

void from_json(const json& j, ErrorData& x);
void to_json(json& j, const ErrorData& x);

void from_json(const json& j, Error& x);
void to_json(json& j, const Error& x);

void from_json(const json& j, ClientInfo& x);
void to_json(json& j, const ClientInfo& x);

void from_json(const json& j, InitializeParams& x);
void to_json(json& j, const InitializeParams& x);

void from_json(const json& j, EngineInfo& x);
void to_json(json& j, const EngineInfo& x);

void from_json(const json& j, Option& x);
void to_json(json& j, const Option& x);

void from_json(const json& j, SupportedRules& x);
void to_json(json& j, const SupportedRules& x);

void from_json(const json& j, InitializeResult& x);
void to_json(json& j, const InitializeResult& x);

void from_json(const json& j, Drafting& x);
void to_json(json& j, const Drafting& x);

void from_json(const json& j, Hands& x);
void to_json(json& j, const Hands& x);

void from_json(const json& j, Start& x);
void to_json(json& j, const Start& x);

void from_json(const json& j, Position& x);
void to_json(json& j, const Position& x);

void from_json(const json& j, RulesetSettings& x);
void to_json(json& j, const RulesetSettings& x);

void from_json(const json& j, Rules& x);
void to_json(json& j, const Rules& x);

void from_json(const json& j, LegalMovesParams& x);
void to_json(json& j, const LegalMovesParams& x);

void from_json(const json& j, LegalMovesResult& x);
void to_json(json& j, const LegalMovesResult& x);

void from_json(const json& j, PlayerClock& x);
void to_json(json& j, const PlayerClock& x);

void from_json(const json& j, Clock& x);
void to_json(json& j, const Clock& x);

void from_json(const json& j, PonderHitParams& x);
void to_json(json& j, const PonderHitParams& x);

void from_json(const json& j, Limits& x);
void to_json(json& j, const Limits& x);

void from_json(const json& j, SearchParams& x);
void to_json(json& j, const SearchParams& x);

void from_json(const json& j, Score& x);
void to_json(json& j, const Score& x);

void from_json(const json& j, Line& x);
void to_json(json& j, const Line& x);

void from_json(const json& j, Stats& x);
void to_json(json& j, const Stats& x);

void from_json(const json& j, SearchResult& x);
void to_json(json& j, const SearchResult& x);

void from_json(const json& j, SetOptionsParams& x);
void to_json(json& j, const SetOptionsParams& x);

void from_json(const json& j, StopParams& x);
void to_json(json& j, const StopParams& x);

void from_json(const json& j, StopResult& x);
void to_json(json& j, const StopResult& x);

void from_json(const json& j, Progress& x);
void to_json(json& j, const Progress& x);

void from_json(const json& j, ErrorKind& x);
void to_json(json& j, const ErrorKind& x);

void from_json(const json& j, Reason& x);
void to_json(json& j, const Reason& x);

void from_json(const json& j, Color& x);
void to_json(json& j, const Color& x);

void from_json(const json& j, Format& x);
void to_json(json& j, const Format& x);

void from_json(const json& j, Betrayal& x);
void to_json(json& j, const Betrayal& x);

void from_json(const json& j, DraftDone& x);
void to_json(json& j, const DraftDone& x);

void from_json(const json& j, DraftEnd& x);
void to_json(json& j, const DraftEnd& x);

void from_json(const json& j, FirstMove& x);
void to_json(json& j, const FirstMove& x);
}  // namespace ugi
namespace nlohmann {
template <>
struct adl_serializer<std::variant<double, int64_t>> {
  static void from_json(const json& j, std::variant<double, int64_t>& x);
  static void to_json(json& j, const std::variant<double, int64_t>& x);
};

template <>
struct adl_serializer<std::variant<bool, double, int64_t, std::string>> {
  static void from_json(const json& j, std::variant<bool, double, int64_t, std::string>& x);
  static void to_json(json& j, const std::variant<bool, double, int64_t, std::string>& x);
};

template <>
struct adl_serializer<std::variant<ugi::RulesetSettings, std::string>> {
  static void from_json(const json& j, std::variant<ugi::RulesetSettings, std::string>& x);
  static void to_json(json& j, const std::variant<ugi::RulesetSettings, std::string>& x);
};

template <>
struct adl_serializer<std::variant<int64_t, std::string>> {
  static void from_json(const json& j, std::variant<int64_t, std::string>& x);
  static void to_json(json& j, const std::variant<int64_t, std::string>& x);
};
}  // namespace nlohmann
namespace ugi {
inline void from_json(const json& j, Status& x) {
  x.over = j.at("over").get<bool>();
  x.winner = get_stack_optional<Color>(j, "winner");
  x.reason = get_stack_optional<Reason>(j, "reason");
}

inline void to_json(json& j, const Status& x) {
  j = json::object();
  j["over"] = x.over;
  if (x.winner) {
    j["winner"] = x.winner;
  }
  if (x.reason) {
    j["reason"] = x.reason;
  }
}

inline void from_json(const json& j, ErrorData& x) {
  x.kind = j.at("kind").get<ErrorKind>();
  x.field = get_stack_optional<std::string>(j, "field");
  x.setting = get_stack_optional<std::string>(j, "setting");
  x.index = get_stack_optional<int64_t>(j, "index");
  x.move = get_stack_optional<std::string>(j, "move");
  x.in = get_stack_optional<std::string>(j, "in");
  x.status = get_stack_optional<Status>(j, "status");
  x.feature = get_stack_optional<std::string>(j, "feature");
  x.option = get_stack_optional<std::string>(j, "option");
}

inline void to_json(json& j, const ErrorData& x) {
  j = json::object();
  j["kind"] = x.kind;
  if (x.field) {
    j["field"] = x.field;
  }
  if (x.setting) {
    j["setting"] = x.setting;
  }
  if (x.index) {
    j["index"] = x.index;
  }
  if (x.move) {
    j["move"] = x.move;
  }
  if (x.in) {
    j["in"] = x.in;
  }
  if (x.status) {
    j["status"] = x.status;
  }
  if (x.feature) {
    j["feature"] = x.feature;
  }
  if (x.option) {
    j["option"] = x.option;
  }
}

inline void from_json(const json& j, Error& x) {
  x.code = j.at("code").get<int64_t>();
  x.message = j.at("message").get<std::string>();
  x.data = j.at("data").get<ErrorData>();
}

inline void to_json(json& j, const Error& x) {
  j = json::object();
  j["code"] = x.code;
  j["message"] = x.message;
  j["data"] = x.data;
}

inline void from_json(const json& j, ClientInfo& x) {
  x.name = j.at("name").get<std::string>();
  x.version = get_stack_optional<std::string>(j, "version");
}

inline void to_json(json& j, const ClientInfo& x) {
  j = json::object();
  j["name"] = x.name;
  if (x.version) {
    j["version"] = x.version;
  }
}

inline void from_json(const json& j, InitializeParams& x) {
  x.versions = j.at("versions").get<std::vector<std::string>>();
  x.client = j.at("client").get<ClientInfo>();
}

inline void to_json(json& j, const InitializeParams& x) {
  j = json::object();
  j["versions"] = x.versions;
  j["client"] = x.client;
}

inline void from_json(const json& j, EngineInfo& x) {
  x.name = j.at("name").get<std::string>();
  x.version = get_stack_optional<std::string>(j, "version");
  x.author = get_stack_optional<std::string>(j, "author");
  x.url = get_stack_optional<std::string>(j, "url");
}

inline void to_json(json& j, const EngineInfo& x) {
  j = json::object();
  j["name"] = x.name;
  if (x.version) {
    j["version"] = x.version;
  }
  if (x.author) {
    j["author"] = x.author;
  }
  if (x.url) {
    j["url"] = x.url;
  }
}

inline void from_json(const json& j, Option& x) {
  x.name = j.at("name").get<std::string>();
  x.description = get_stack_optional<std::string>(j, "description");
  x.type = j.at("type").get<std::string>();
  x.default_value = j.at("default").get<OptionValue>();
  x.min = get_stack_optional<std::variant<double, int64_t>>(j, "min");
  x.max = get_stack_optional<std::variant<double, int64_t>>(j, "max");
  x.choices = get_stack_optional<std::vector<std::string>>(j, "choices");
}

inline void to_json(json& j, const Option& x) {
  j = json::object();
  j["name"] = x.name;
  if (x.description) {
    j["description"] = x.description;
  }
  j["type"] = x.type;
  j["default"] = x.default_value;
  if (x.min) {
    j["min"] = x.min;
  }
  if (x.max) {
    j["max"] = x.max;
  }
  if (x.choices) {
    j["choices"] = x.choices;
  }
}

inline void from_json(const json& j, SupportedRules& x) {
  x.format = j.at("format").get<std::string>();
  x.ruleset = j.at("ruleset").get<std::string>();
}

inline void to_json(json& j, const SupportedRules& x) {
  j = json::object();
  j["format"] = x.format;
  j["ruleset"] = x.ruleset;
}

inline void from_json(const json& j, InitializeResult& x) {
  x.version = j.at("version").get<std::string>();
  x.engine = j.at("engine").get<EngineInfo>();
  x.rules = j.at("rules").get<std::vector<SupportedRules>>();
  x.custom_rules = get_stack_optional<bool>(j, "customRules");
  x.limits = j.at("limits").get<std::vector<std::string>>();
  x.features = j.at("features").get<std::vector<std::string>>();
  x.options = j.at("options").get<std::vector<Option>>();
}

inline void to_json(json& j, const InitializeResult& x) {
  j = json::object();
  j["version"] = x.version;
  j["engine"] = x.engine;
  j["rules"] = x.rules;
  if (x.custom_rules) {
    j["customRules"] = x.custom_rules;
  }
  j["limits"] = x.limits;
  j["features"] = x.features;
  j["options"] = x.options;
}

inline void from_json(const json& j, Drafting& x) {
  x.white = j.at("white").get<bool>();
  x.black = j.at("black").get<bool>();
}

inline void to_json(json& j, const Drafting& x) {
  j = json::object();
  j["white"] = x.white;
  j["black"] = x.black;
}

inline void from_json(const json& j, Hands& x) {
  x.white = j.at("white").get<std::map<std::string, int64_t>>();
  x.black = j.at("black").get<std::map<std::string, int64_t>>();
}

inline void to_json(json& j, const Hands& x) {
  j = json::object();
  j["white"] = x.white;
  j["black"] = x.black;
}

inline void from_json(const json& j, Start& x) {
  x.board = j.at("board").get<std::string>();
  x.hands = j.at("hands").get<Hands>();
  x.turn = j.at("turn").get<Color>();
  x.drafting = get_stack_optional<Drafting>(j, "drafting");
  x.first_player = get_stack_optional<Color>(j, "firstPlayer");
  x.ply = get_stack_optional<int64_t>(j, "ply");
}

inline void to_json(json& j, const Start& x) {
  j = json::object();
  j["board"] = x.board;
  j["hands"] = x.hands;
  j["turn"] = x.turn;
  if (x.drafting) {
    j["drafting"] = x.drafting;
  }
  if (x.first_player) {
    j["firstPlayer"] = x.first_player;
  }
  if (x.ply) {
    j["ply"] = x.ply;
  }
}

inline void from_json(const json& j, Position& x) {
  x.start = get_stack_optional<Start>(j, "start");
  x.moves = j.at("moves").get<std::vector<std::string>>();
}

inline void to_json(json& j, const Position& x) {
  j = json::object();
  if (x.start) {
    j["start"] = x.start;
  }
  j["moves"] = x.moves;
}

inline void from_json(const json& j, RulesetSettings& x) {
  x.draft_done = get_stack_optional<DraftDone>(j, "draftDone");
  x.draft_end = get_stack_optional<DraftEnd>(j, "draftEnd");
  x.first_move = get_stack_optional<FirstMove>(j, "firstMove");
  x.betrayal = get_stack_optional<Betrayal>(j, "betrayal");
  x.expose_marshal = get_stack_optional<bool>(j, "exposeMarshal");
  x.ply_limit = get_stack_optional<int64_t>(j, "plyLimit");
}

inline void to_json(json& j, const RulesetSettings& x) {
  j = json::object();
  if (x.draft_done) {
    j["draftDone"] = x.draft_done;
  }
  if (x.draft_end) {
    j["draftEnd"] = x.draft_end;
  }
  if (x.first_move) {
    j["firstMove"] = x.first_move;
  }
  if (x.betrayal) {
    j["betrayal"] = x.betrayal;
  }
  if (x.expose_marshal) {
    j["exposeMarshal"] = x.expose_marshal;
  }
  if (x.ply_limit) {
    j["plyLimit"] = x.ply_limit;
  }
}

inline void from_json(const json& j, Rules& x) {
  x.format = j.at("format").get<Format>();
  x.ruleset = j.at("ruleset").get<Ruleset>();
}

inline void to_json(json& j, const Rules& x) {
  j = json::object();
  j["format"] = x.format;
  j["ruleset"] = x.ruleset;
}

inline void from_json(const json& j, LegalMovesParams& x) {
  x.rules = j.at("rules").get<Rules>();
  x.position = j.at("position").get<Position>();
}

inline void to_json(json& j, const LegalMovesParams& x) {
  j = json::object();
  j["rules"] = x.rules;
  j["position"] = x.position;
}

inline void from_json(const json& j, LegalMovesResult& x) {
  x.moves = j.at("moves").get<std::vector<std::string>>();
  x.turn = get_stack_optional<Color>(j, "turn");
  x.status = j.at("status").get<Status>();
}

inline void to_json(json& j, const LegalMovesResult& x) {
  j = json::object();
  j["moves"] = x.moves;
  if (x.turn) {
    j["turn"] = x.turn;
  }
  j["status"] = x.status;
}

inline void from_json(const json& j, PlayerClock& x) {
  x.remaining_ms = j.at("remainingMs").get<int64_t>();
  x.increment_ms = get_stack_optional<int64_t>(j, "incrementMs");
  x.byoyomi_ms = get_stack_optional<int64_t>(j, "byoyomiMs");
}

inline void to_json(json& j, const PlayerClock& x) {
  j = json::object();
  j["remainingMs"] = x.remaining_ms;
  if (x.increment_ms) {
    j["incrementMs"] = x.increment_ms;
  }
  if (x.byoyomi_ms) {
    j["byoyomiMs"] = x.byoyomi_ms;
  }
}

inline void from_json(const json& j, Clock& x) {
  x.white = j.at("white").get<PlayerClock>();
  x.black = j.at("black").get<PlayerClock>();
}

inline void to_json(json& j, const Clock& x) {
  j = json::object();
  j["white"] = x.white;
  j["black"] = x.black;
}

inline void from_json(const json& j, PonderHitParams& x) {
  x.search = j.at("search").get<Id>();
  x.clock = get_stack_optional<Clock>(j, "clock");
}

inline void to_json(json& j, const PonderHitParams& x) {
  j = json::object();
  j["search"] = x.search;
  if (x.clock) {
    j["clock"] = x.clock;
  }
}

inline void from_json(const json& j, Limits& x) {
  x.time_ms = get_stack_optional<int64_t>(j, "timeMs");
  x.nodes = get_stack_optional<int64_t>(j, "nodes");
  x.depth = get_stack_optional<int64_t>(j, "depth");
  x.clock = get_stack_optional<Clock>(j, "clock");
  x.infinite = get_stack_optional<bool>(j, "infinite");
}

inline void to_json(json& j, const Limits& x) {
  j = json::object();
  if (x.time_ms) {
    j["timeMs"] = x.time_ms;
  }
  if (x.nodes) {
    j["nodes"] = x.nodes;
  }
  if (x.depth) {
    j["depth"] = x.depth;
  }
  if (x.clock) {
    j["clock"] = x.clock;
  }
  if (x.infinite) {
    j["infinite"] = x.infinite;
  }
}

inline void from_json(const json& j, SearchParams& x) {
  x.rules = j.at("rules").get<Rules>();
  x.position = j.at("position").get<Position>();
  x.limits = j.at("limits").get<Limits>();
  x.game = get_stack_optional<std::string>(j, "game");
  x.progress = get_stack_optional<bool>(j, "progress");
  x.lines = get_stack_optional<int64_t>(j, "lines");
  x.only = get_stack_optional<std::vector<std::string>>(j, "only");
  x.seed = get_stack_optional<int64_t>(j, "seed");
  x.ponder = get_stack_optional<bool>(j, "ponder");
}

inline void to_json(json& j, const SearchParams& x) {
  j = json::object();
  j["rules"] = x.rules;
  j["position"] = x.position;
  j["limits"] = x.limits;
  if (x.game) {
    j["game"] = x.game;
  }
  if (x.progress) {
    j["progress"] = x.progress;
  }
  if (x.lines) {
    j["lines"] = x.lines;
  }
  if (x.only) {
    j["only"] = x.only;
  }
  if (x.seed) {
    j["seed"] = x.seed;
  }
  if (x.ponder) {
    j["ponder"] = x.ponder;
  }
}

inline void from_json(const json& j, Score& x) {
  x.wdl = get_stack_optional<std::vector<double>>(j, "wdl");
  x.cp = get_stack_optional<int64_t>(j, "cp");
  x.mate = get_stack_optional<int64_t>(j, "mate");
}

inline void to_json(json& j, const Score& x) {
  j = json::object();
  if (x.wdl) {
    j["wdl"] = x.wdl;
  }
  if (x.cp) {
    j["cp"] = x.cp;
  }
  if (x.mate) {
    j["mate"] = x.mate;
  }
}

inline void from_json(const json& j, Line& x) {
  x.moves = j.at("moves").get<std::vector<std::string>>();
  x.score = get_stack_optional<Score>(j, "score");
}

inline void to_json(json& j, const Line& x) {
  j = json::object();
  j["moves"] = x.moves;
  if (x.score) {
    j["score"] = x.score;
  }
}

inline void from_json(const json& j, Stats& x) {
  x.nodes = get_stack_optional<int64_t>(j, "nodes");
  x.depth = get_stack_optional<int64_t>(j, "depth");
  x.time_ms = get_stack_optional<int64_t>(j, "timeMs");
}

inline void to_json(json& j, const Stats& x) {
  j = json::object();
  if (x.nodes) {
    j["nodes"] = x.nodes;
  }
  if (x.depth) {
    j["depth"] = x.depth;
  }
  if (x.time_ms) {
    j["timeMs"] = x.time_ms;
  }
}

inline void from_json(const json& j, SearchResult& x) {
  x.move = j.at("move").get<std::string>();
  x.lines = get_stack_optional<std::vector<Line>>(j, "lines");
  x.stats = get_stack_optional<Stats>(j, "stats");
}

inline void to_json(json& j, const SearchResult& x) {
  j = json::object();
  j["move"] = x.move;
  if (x.lines) {
    j["lines"] = x.lines;
  }
  if (x.stats) {
    j["stats"] = x.stats;
  }
}

inline void from_json(const json& j, SetOptionsParams& x) {
  x.options = j.at("options").get<std::map<std::string, OptionValue>>();
}

inline void to_json(json& j, const SetOptionsParams& x) {
  j = json::object();
  j["options"] = x.options;
}

inline void from_json(const json& j, StopParams& x) {
  x.search = j.at("search").get<Id>();
  x.discard = get_stack_optional<bool>(j, "discard");
}

inline void to_json(json& j, const StopParams& x) {
  j = json::object();
  j["search"] = x.search;
  if (x.discard) {
    j["discard"] = x.discard;
  }
}

inline void from_json(const json& j, StopResult& x) {
  x.stopped = j.at("stopped").get<bool>();
}

inline void to_json(json& j, const StopResult& x) {
  j = json::object();
  j["stopped"] = x.stopped;
}

inline void from_json(const json& j, Progress& x) {
  x.lines = get_stack_optional<std::vector<Line>>(j, "lines");
  x.stats = get_stack_optional<Stats>(j, "stats");
}

inline void to_json(json& j, const Progress& x) {
  j = json::object();
  if (x.lines) {
    j["lines"] = x.lines;
  }
  if (x.stats) {
    j["stats"] = x.stats;
  }
}

inline void from_json(const json& j, ErrorKind& x) {
  if (j == "busy") {
    x = ErrorKind::busy;
  } else if (j == "cancelled") {
    x = ErrorKind::cancelled;
  } else if (j == "engineFailure") {
    x = ErrorKind::engine_failure;
  } else if (j == "gameOver") {
    x = ErrorKind::game_over;
  } else if (j == "illegalMove") {
    x = ErrorKind::illegal_move;
  } else if (j == "invalidOption") {
    x = ErrorKind::invalid_option;
  } else if (j == "invalidParams") {
    x = ErrorKind::invalid_params;
  } else if (j == "invalidPosition") {
    x = ErrorKind::invalid_position;
  } else if (j == "invalidRequest") {
    x = ErrorKind::invalid_request;
  } else if (j == "notInitialized") {
    x = ErrorKind::not_initialized;
  } else if (j == "parseError") {
    x = ErrorKind::parse_error;
  } else if (j == "unknownMethod") {
    x = ErrorKind::unknown_method;
  } else if (j == "unsupportedFeature") {
    x = ErrorKind::unsupported_feature;
  } else if (j == "unsupportedRules") {
    x = ErrorKind::unsupported_rules;
  } else if (j == "unsupportedVersion") {
    x = ErrorKind::unsupported_version;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const ErrorKind& x) {
  switch (x) {
    case ErrorKind::busy:
      j = "busy";
      break;
    case ErrorKind::cancelled:
      j = "cancelled";
      break;
    case ErrorKind::engine_failure:
      j = "engineFailure";
      break;
    case ErrorKind::game_over:
      j = "gameOver";
      break;
    case ErrorKind::illegal_move:
      j = "illegalMove";
      break;
    case ErrorKind::invalid_option:
      j = "invalidOption";
      break;
    case ErrorKind::invalid_params:
      j = "invalidParams";
      break;
    case ErrorKind::invalid_position:
      j = "invalidPosition";
      break;
    case ErrorKind::invalid_request:
      j = "invalidRequest";
      break;
    case ErrorKind::not_initialized:
      j = "notInitialized";
      break;
    case ErrorKind::parse_error:
      j = "parseError";
      break;
    case ErrorKind::unknown_method:
      j = "unknownMethod";
      break;
    case ErrorKind::unsupported_feature:
      j = "unsupportedFeature";
      break;
    case ErrorKind::unsupported_rules:
      j = "unsupportedRules";
      break;
    case ErrorKind::unsupported_version:
      j = "unsupportedVersion";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, Reason& x) {
  if (j == "insufficient-material") {
    x = Reason::insufficient_material;
  } else if (j == "marshal-captured") {
    x = Reason::marshal_captured;
  } else if (j == "mate") {
    x = Reason::mate;
  } else if (j == "ply-limit") {
    x = Reason::ply_limit;
  } else if (j == "repetition") {
    x = Reason::repetition;
  } else if (j == "stalemate") {
    x = Reason::stalemate;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const Reason& x) {
  switch (x) {
    case Reason::insufficient_material:
      j = "insufficient-material";
      break;
    case Reason::marshal_captured:
      j = "marshal-captured";
      break;
    case Reason::mate:
      j = "mate";
      break;
    case Reason::ply_limit:
      j = "ply-limit";
      break;
    case Reason::repetition:
      j = "repetition";
      break;
    case Reason::stalemate:
      j = "stalemate";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, Color& x) {
  if (j == "black") {
    x = Color::black;
  } else if (j == "white") {
    x = Color::white;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const Color& x) {
  switch (x) {
    case Color::black:
      j = "black";
      break;
    case Color::white:
      j = "white";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, Format& x) {
  if (j == "advanced") {
    x = Format::advanced;
  } else if (j == "beginner") {
    x = Format::beginner;
  } else if (j == "intermediate") {
    x = Format::intermediate;
  } else if (j == "intro") {
    x = Format::intro;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const Format& x) {
  switch (x) {
    case Format::advanced:
      j = "advanced";
      break;
    case Format::beginner:
      j = "beginner";
      break;
    case Format::intermediate:
      j = "intermediate";
      break;
    case Format::intro:
      j = "intro";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, Betrayal& x) {
  if (j == "all") {
    x = Betrayal::all;
  } else if (j == "any") {
    x = Betrayal::any;
  } else if (j == "any-if-all") {
    x = Betrayal::any_if_all;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const Betrayal& x) {
  switch (x) {
    case Betrayal::all:
      j = "all";
      break;
    case Betrayal::any:
      j = "any";
      break;
    case Betrayal::any_if_all:
      j = "any-if-all";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, DraftDone& x) {
  if (j == "own-turn") {
    x = DraftDone::own_turn;
  } else if (j == "with-placement") {
    x = DraftDone::with_placement;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const DraftDone& x) {
  switch (x) {
    case DraftDone::own_turn:
      j = "own-turn";
      break;
    case DraftDone::with_placement:
      j = "with-placement";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, DraftEnd& x) {
  if (j == "all-placed") {
    x = DraftEnd::all_placed;
  } else if (j == "both-done") {
    x = DraftEnd::both_done;
  } else if (j == "second-player-done") {
    x = DraftEnd::second_player_done;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const DraftEnd& x) {
  switch (x) {
    case DraftEnd::all_placed:
      j = "all-placed";
      break;
    case DraftEnd::both_done:
      j = "both-done";
      break;
    case DraftEnd::second_player_done:
      j = "second-player-done";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}

inline void from_json(const json& j, FirstMove& x) {
  if (j == "first-done") {
    x = FirstMove::first_done;
  } else if (j == "first-player") {
    x = FirstMove::first_player;
  } else if (j == "last-done") {
    x = FirstMove::last_done;
  } else if (j == "second-player") {
    x = FirstMove::second_player;
  } else {
    throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void to_json(json& j, const FirstMove& x) {
  switch (x) {
    case FirstMove::first_done:
      j = "first-done";
      break;
    case FirstMove::first_player:
      j = "first-player";
      break;
    case FirstMove::last_done:
      j = "last-done";
      break;
    case FirstMove::second_player:
      j = "second-player";
      break;
    default:
      throw std::runtime_error("Unexpected value in enumeration \"[object Object]\": " +
                               std::to_string(static_cast<int>(x)));
  }
}
}  // namespace ugi
namespace nlohmann {
inline void adl_serializer<std::variant<double, int64_t>>::from_json(
    const json& j, std::variant<double, int64_t>& x) {
  if (j.is_number_integer()) {
    x = j.get<int64_t>();
  } else if (j.is_number()) {
    x = j.get<double>();
  } else {
    throw std::runtime_error("Could not deserialise!");
  }
}

inline void adl_serializer<std::variant<double, int64_t>>::to_json(
    json& j, const std::variant<double, int64_t>& x) {
  switch (x.index()) {
    case 0:
      j = std::get<double>(x);
      break;
    case 1:
      j = std::get<int64_t>(x);
      break;
    default:
      throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void adl_serializer<std::variant<bool, double, int64_t, std::string>>::from_json(
    const json& j, std::variant<bool, double, int64_t, std::string>& x) {
  if (j.is_boolean()) {
    x = j.get<bool>();
  } else if (j.is_number_integer()) {
    x = j.get<int64_t>();
  } else if (j.is_number()) {
    x = j.get<double>();
  } else if (j.is_string()) {
    x = j.get<std::string>();
  } else {
    throw std::runtime_error("Could not deserialise!");
  }
}

inline void adl_serializer<std::variant<bool, double, int64_t, std::string>>::to_json(
    json& j, const std::variant<bool, double, int64_t, std::string>& x) {
  switch (x.index()) {
    case 0:
      j = std::get<bool>(x);
      break;
    case 1:
      j = std::get<double>(x);
      break;
    case 2:
      j = std::get<int64_t>(x);
      break;
    case 3:
      j = std::get<std::string>(x);
      break;
    default:
      throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void adl_serializer<std::variant<ugi::RulesetSettings, std::string>>::from_json(
    const json& j, std::variant<ugi::RulesetSettings, std::string>& x) {
  if (j.is_string()) {
    x = j.get<std::string>();
  } else if (j.is_object()) {
    x = j.get<ugi::RulesetSettings>();
  } else {
    throw std::runtime_error("Could not deserialise!");
  }
}

inline void adl_serializer<std::variant<ugi::RulesetSettings, std::string>>::to_json(
    json& j, const std::variant<ugi::RulesetSettings, std::string>& x) {
  switch (x.index()) {
    case 0:
      j = std::get<ugi::RulesetSettings>(x);
      break;
    case 1:
      j = std::get<std::string>(x);
      break;
    default:
      throw std::runtime_error("Input JSON does not conform to schema!");
  }
}

inline void adl_serializer<std::variant<int64_t, std::string>>::from_json(
    const json& j, std::variant<int64_t, std::string>& x) {
  if (j.is_number_integer()) {
    x = j.get<int64_t>();
  } else if (j.is_string()) {
    x = j.get<std::string>();
  } else {
    throw std::runtime_error("Could not deserialise!");
  }
}

inline void adl_serializer<std::variant<int64_t, std::string>>::to_json(
    json& j, const std::variant<int64_t, std::string>& x) {
  switch (x.index()) {
    case 0:
      j = std::get<int64_t>(x);
      break;
    case 1:
      j = std::get<std::string>(x);
      break;
    default:
      throw std::runtime_error("Input JSON does not conform to schema!");
  }
}
}  // namespace nlohmann
