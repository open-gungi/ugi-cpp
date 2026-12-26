#include "messages.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <ugi/notation.hpp>
#include <utility>
#include <vector>

#include "board_text.hpp"

namespace ugi::detail {
namespace {

// A check throws Unfit if the value is not what the check is called.
using Check = void (*)(const json&);

constexpr std::int64_t kLargestInteger = (std::int64_t{1} << 53) - 1;

void check_at(const std::string& place, const json& value, Check check) {
  try {
    check(value);
  } catch (const Unfit& unfit) {
    throw unfit.inside(place);
  }
}

void needed(const json& object, const char* name, Check check) {
  const auto field = object.find(name);
  if (field == object.end()) {
    throw Unfit(name, "is missing");
  }
  check_at(name, *field, check);
}

void possible(const json& object, const char* name, Check check) {
  if (object.contains(name)) {
    needed(object, name, check);
  }
}

void one_of(const json& object, std::initializer_list<const char*> names) {
  if (std::ranges::none_of(names, [&](auto name) { return object.contains(name); })) {
    throw Unfit("is empty");
  }
}

void require(bool condition, const char* problem) {
  if (!condition) {
    throw Unfit(problem);
  }
}

// Simple values

void object(const json& value) {
  require(value.is_object(), "is no object");
}
void boolean(const json& value) {
  require(value.is_boolean(), "is no boolean");
}
void text(const json& value) {
  require(value.is_string(), "is no text");
}

void some_text(const json& value) {
  text(value);
  require(!value.get_ref<const std::string&>().empty(), "is empty");
}

// An integer from -(2^53 - 1) to 2^53 - 1. An unsigned one must not be read as a signed one before
// it is known to be small.
bool is_small_integer(const json& value) {
  if (value.is_number_unsigned()) {
    return value.get<std::uint64_t>() <= std::uint64_t{kLargestInteger};
  }
  return value.is_number_integer() && value.get<std::int64_t>() >= -kLargestInteger &&
         value.get<std::int64_t>() <= kLargestInteger;
}

// Written without a point: `3.0` is none.
void integer(const json& value) {
  require(value.is_number_integer(), "is no integer");
  require(is_small_integer(value), "is beyond 2^53 - 1");
}

void count(const json& value) {
  integer(value);
  require(value.get<std::int64_t>() >= 0, "is negative");
}

void positive(const json& value) {
  integer(value);
  require(value.get<std::int64_t>() >= 1, "is less than 1");
}

void number(const json& value) {
  require(value.is_number() && std::isfinite(value.get<double>()), "is no number");
}

void chance(const json& value) {
  number(value);
  require(value.get<double>() >= 0 && value.get<double>() <= 1, "is not from 0 to 1");
}

// A text of an enumeration
template <class Enumeration>
void known(const json& value) {
  try {
    value.get<Enumeration>();
  } catch (const std::runtime_error&) {
    throw Unfit("is none of the values that the protocol knows");
  }
}

void color_or_null(const json& value) {
  if (!value.is_null()) {
    known<Color>(value);
  }
}

void move(const json& value) {
  text(value);
  require(parse_move(value.get_ref<const std::string&>()).has_value(), "is no move");
}

void board(const json& value) {
  text(value);
  require(is_board_text(value.get_ref<const std::string&>()), "is no board");
}

// Lists

void list(const json& value) {
  require(value.is_array(), "is no list");
}

template <Check check>
void list_of(const json& value) {
  list(value);
  for (std::size_t i = 0; i < value.size(); ++i) {
    check_at("[" + std::to_string(i) + "]", value[i], check);
  }
}

template <Check check>
void some(const json& value) {
  list_of<check>(value);
  require(!value.empty(), "is empty");
}

template <Check check>
void all_different(const json& value) {
  list_of<check>(value);
  auto texts = value.get<std::vector<std::string>>();
  std::ranges::sort(texts);
  require(std::ranges::adjacent_find(texts) == texts.end(), "names something twice");
}

// What a program sends. The types leave no room for fields that the protocol does not know.

void settings(const json& value) {
  possible(value, "plyLimit", positive);
}

void ruleset(const json& value) {
  if (value.is_string()) {
    some_text(value);
  } else {
    settings(value);
  }
}

void rules(const json& value) {
  needed(value, "ruleset", ruleset);
}

void hand(const json& value) {
  constexpr std::string_view kPieces = "MGLJSNRYFPCAKT";
  for (const auto& [piece, number] : value.items()) {
    if (piece.size() != 1 || kPieces.find(piece) == std::string_view::npos) {
      throw Unfit(piece, "is no piece");
    }
    check_at(piece, number, positive);
  }
}

void hands(const json& value) {
  needed(value, "white", hand);
  needed(value, "black", hand);
}

void start(const json& value) {
  needed(value, "board", board);
  needed(value, "hands", hands);
  possible(value, "ply", count);
}

void position(const json& value) {
  possible(value, "start", start);
}

void player_clock(const json& value) {
  needed(value, "remainingMs", count);
  possible(value, "incrementMs", count);
  possible(value, "byoyomiMs", count);
}

void clock(const json& value) {
  needed(value, "white", player_clock);
  needed(value, "black", player_clock);
}

void limits(const json& value) {
  one_of(value, {"timeMs", "nodes", "depth", "clock", "infinite"});
  possible(value, "timeMs", positive);
  possible(value, "nodes", positive);
  possible(value, "depth", positive);
  possible(value, "clock", clock);
  possible(value, "infinite", [](const json& is) { require(is == true, "can only be true"); });
  require(!value.contains("infinite") || value.size() == 1, "has more than infinite");
}

void option_value(const json& value) {
  if (value.is_number_integer()) {
    integer(value);
  } else if (value.is_number()) {
    number(value);
  }
}

void option_values(const json& value) {
  for (const auto& [name, option] : value.items()) {
    check_at(name, option, option_value);
  }
}

void check_params(Method method, const json& params) {
  switch (method) {
    case Method::set_options:
      return needed(params, "options", option_values);
    case Method::legal_moves:
      needed(params, "rules", rules);
      return needed(params, "position", position);
    case Method::search:
      needed(params, "rules", rules);
      needed(params, "position", position);
      needed(params, "limits", limits);
      possible(params, "lines", positive);
      possible(params, "only", some<text>);
      return possible(params, "seed", integer);
    case Method::ponder_hit:
      return possible(params, "clock", clock);
    case Method::initialize:
    case Method::ping:
    case Method::stop:
    case Method::close:
      return;
  }
}

// What an engine sends. Fields that are not looked at here may be there and mean nothing.

void score(const json& value) {
  object(value);
  one_of(value, {"wdl", "cp", "mate"});
  possible(value, "wdl", [](const json& chances) {
    list_of<chance>(chances);
    require(chances.size() == 3, "has not three numbers");
  });
  possible(value, "cp", integer);
  possible(value, "mate", [](const json& moves) {
    integer(moves);
    require(moves != 0, "is 0");
  });
}

void line(const json& value) {
  object(value);
  needed(value, "moves", some<move>);
  possible(value, "score", score);
}

void stats(const json& value) {
  object(value);
  possible(value, "nodes", count);
  possible(value, "depth", count);
  possible(value, "timeMs", count);
}

void progress(const json& value) {
  object(value);
  needed(value, "search", integer);
  possible(value, "lines", list_of<line>);
  possible(value, "stats", stats);
}

void search_result(const json& value) {
  object(value);
  needed(value, "move", move);
  possible(value, "lines", list_of<line>);
  possible(value, "stats", stats);
}

void stop_result(const json& value) {
  object(value);
  needed(value, "stopped", boolean);
}

void status(const json& value) {
  object(value);
  needed(value, "over", boolean);
  if (value["over"] == true) {
    needed(value, "winner", color_or_null);
    needed(value, "reason", known<Reason>);
  }
}

void legal_moves_result(const json& value) {
  object(value);
  needed(value, "moves", all_different<move>);
  needed(value, "status", status);
  if (value["status"]["over"] == true) {
    require(value["moves"].empty(), "has moves in a game that is over");
    require(!value.contains("turn"), "has a turn in a game that is over");
  } else {
    needed(value, "turn", known<Color>);
  }
}

void engine_info(const json& value) {
  object(value);
  needed(value, "name", text);
  possible(value, "version", text);
  possible(value, "author", text);
  possible(value, "url", text);
}

void supported_rules(const json& value) {
  object(value);
  needed(value, "format", text);
  needed(value, "ruleset", text);
}

void option(const json& value) {
  object(value);
  needed(value, "name", some_text);
  needed(value, "type", text);
  needed(value, "default", [](const json& any) {
    require(any.is_boolean() || any.is_number() || any.is_string(),
            "is no boolean, number or text");
  });
  possible(value, "description", text);
  possible(value, "min", number);
  possible(value, "max", number);
  possible(value, "choices", some<text>);

  const auto type = value["type"].get<std::string>();
  constexpr std::array<std::pair<const char*, Check>, 5> kDefaults{{{"boolean", boolean},
                                                                    {"integer", integer},
                                                                    {"number", number},
                                                                    {"string", text},
                                                                    {"choice", text}}};
  for (const auto& [name, check] : kDefaults) {
    if (type == name) {
      needed(value, "default", check);
    }
  }
  if (type == "integer") {
    possible(value, "min", integer);
    possible(value, "max", integer);
  }
  if (type == "choice") {
    needed(value, "choices", some<text>);
  }
}

void initialize_result(const json& value) {
  object(value);
  needed(value, "version", text);
  needed(value, "engine", engine_info);
  needed(value, "rules", some<supported_rules>);
  possible(value, "customRules", boolean);
  needed(value, "limits", all_different<text>);
  needed(value, "features", all_different<text>);
  needed(value, "options", list_of<option>);
  const json& names = value["limits"];
  require(std::ranges::find(names, "timeMs") != names.end(), "has no limit timeMs");
  require(value["version"].get_ref<const std::string&>() == kVersion,
          "has a version that was not offered");
}

// Errors: each kind has its code and its fields.

struct ErrorField {
  const char* name;
  Check check;
  bool always;
};

struct ErrorRow {
  const char* kind;
  int code;
  std::vector<ErrorField> fields;
};

void only(const json& value) {
  require(value == "only", "is not \"only\"");
}

const std::vector<ErrorRow>& error_rows() {
  static const std::vector<ErrorRow> rows{
      {"parseError", -32700, {}},
      {"invalidRequest", -32600, {}},
      {"unknownMethod", -32601, {}},
      {"invalidParams", -32602, {{"field", text, true}}},
      {"engineFailure", -32603, {}},
      {"notInitialized", 1, {}},
      {"unsupportedVersion", 2, {}},
      {"unsupportedRules", 3, {{"setting", text, false}}},
      {"invalidPosition", 4, {}},
      {"illegalMove", 5, {{"index", count, true}, {"move", text, true}, {"in", only, false}}},
      {"gameOver", 6, {{"status", status, true}}},
      {"busy", 7, {}},
      {"cancelled", 8, {}},
      {"unsupportedFeature", 9, {{"feature", text, true}}},
      {"invalidOption", 10, {{"option", text, true}}},
  };
  return rows;
}

const ErrorRow& error_row(const json& kind) {
  for (const ErrorRow& row : error_rows()) {
    if (kind == row.kind) {
      return row;
    }
  }
  throw Unfit("data.kind", "is none that the protocol knows");
}

// What the types would misread must not reach them as it is: the end of a game that goes on, fields
// that belong to errors of another kind, and numbers that are too large for an integer.
//
// Values are moved, never copied: how deep one is that nobody has asked for is up to the engine,
// and a copy takes the stack for it. To read, move, compare and destroy it does not.

void tidy_status(json& value) {
  if (value["over"] == false) {
    value = {{"over", false}};
  }
}

// Only an option of the type `integer` has to keep to small integers.
void tidy_option(json& value) {
  for (const char* name : {"default", "min", "max"}) {
    const auto field = value.find(name);
    if (field != value.end() && field->is_number_integer() && !is_small_integer(*field)) {
      *field = field->get<double>();
    }
  }
}

Error to_error(json value) {
  object(value);
  needed(value, "code", integer);
  needed(value, "message", text);
  needed(value, "data", object);
  json data = std::move(value["data"]);
  needed(data, "kind", text);
  const ErrorRow& row = error_row(data["kind"]);
  require(value["code"] == row.code, "has a code that does not go with its kind");

  json known_data{{"kind", row.kind}};
  for (const auto& field : row.fields) {
    if (field.always || data.contains(field.name)) {
      needed(data, field.name, field.check);
      known_data[field.name] = std::move(data[field.name]);
    }
  }
  if (known_data.contains("status")) {
    tidy_status(known_data["status"]);
  }
  value["data"] = std::move(known_data);
  return value.get<Error>();
}

const char* name_of(Method method) {
  switch (method) {
    case Method::initialize:
      return "initialize";
    case Method::ping:
      return "ping";
    case Method::set_options:
      return "setOptions";
    case Method::legal_moves:
      return "legalMoves";
    case Method::search:
      return "search";
    case Method::stop:
      return "stop";
    case Method::ponder_hit:
      return "ponderHit";
    case Method::close:
      break;
  }
  return "quit";
}

// An id fits only as an integer, as this library gives no other.
std::int64_t read_id(const json& object, const char* name) {
  const auto id = object.find(name);
  if (id == object.end() || !id->is_number_integer()) {
    throw Unfit("answers no open request");
  }
  needed(object, name, integer);
  return id->get<std::int64_t>();
}

}  // namespace

std::string write_request(std::int64_t id, Method method, const json& params) {
  json message{{"jsonrpc", "2.0"}, {"id", id}, {"method", name_of(method)}};
  if (!params.is_null()) {
    message["params"] = params;
  }
  try {
    check_params(method, params);
    return message.dump();
  } catch (const Unfit& unfit) {
    throw std::invalid_argument("ugi: " + std::string(unfit.what()));
  } catch (const json::type_error&) {
    throw std::invalid_argument("ugi: a text in the params is no UTF-8");
  }
}

std::string write_quit() {
  return json{{"jsonrpc", "2.0"}, {"method", name_of(Method::close)}}.dump();
}

Message read_message(std::string_view line) {
  // The parser reads over the one, and takes the other for the end of the text.
  require(!line.starts_with("\xEF\xBB\xBF"), "begins with a byte order mark");
  require(line.find('\0') == std::string_view::npos, "is no JSON, with a NUL in it");
  json message = json::parse(line, nullptr, /*allow_exceptions=*/false);
  require(!message.is_discarded(), "is no JSON");
  object(message);
  require(message.contains("jsonrpc") && message["jsonrpc"] == "2.0", "has no jsonrpc 2.0");

  if (message.contains("id")) {
    const std::int64_t id = read_id(message, "id");
    require(message.contains("result") != message.contains("error"),
            "has not either a result or an error");
    if (message.contains("error")) {
      return Response{.id = id, .answer = to_error(std::move(message["error"]))};
    }
    return Response{.id = id, .answer = std::move(message["result"])};
  }

  needed(message, "method", text);
  if (message["method"] != "progress") {
    return Unknown{};
  }
  needed(message, "params", progress);
  const json& params = message["params"];
  return IncomingProgress{.search = read_id(params, "search"), .progress = params.get<Progress>()};
}

Result read_result(Method method, json value) {
  switch (method) {
    case Method::initialize:
      initialize_result(value);
      std::ranges::for_each(value["options"], tidy_option);
      return value.get<InitializeResult>();
    case Method::legal_moves:
      legal_moves_result(value);
      tidy_status(value["status"]);
      return value.get<LegalMovesResult>();
    case Method::search:
      search_result(value);
      return value.get<SearchResult>();
    case Method::stop:
      stop_result(value);
      return value.get<StopResult>();
    case Method::ping:
    case Method::set_options:
    case Method::ponder_hit:
    case Method::close:
      break;
  }
  object(value);
  return Nothing{};
}

}  // namespace ugi::detail
