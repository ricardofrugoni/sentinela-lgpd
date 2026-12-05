#include "sentinela/json.hpp"
#include "testing.hpp"

using namespace sentinela;

TEST_CASE(json_escape) {
    CHECK_EQ(json::escape("a\"b\\c\nd\te"), "a\\\"b\\\\c\\nd\\te");
    CHECK_EQ(json::escape(std::string("x\x01y", 3)), "x\\u0001y");
    CHECK_EQ(json::escape("São Paulo"), "São Paulo");
}

TEST_CASE(json_parse) {
    const auto members = json::parse_string_object(" { \"a\" : \"1\" ,\n\"b\":\"dois\\n\\\"três\\\"\" } ");
    CHECK_EQ(members.size(), 2u);
    CHECK_EQ(members[0].first, "a");
    CHECK_EQ(members[1].second, "dois\n\"três\"");
}

TEST_CASE(json_parse_unicode) {
    const auto members = json::parse_string_object(R"({"k": "João 😀"})");
    CHECK_EQ(members.at(0).second, "João 😀");
}

TEST_CASE(json_parse_erros) {
    CHECK_THROWS(json::parse_string_object(""));
    CHECK_THROWS(json::parse_string_object(R"({"a": 1})"));
    CHECK_THROWS(json::parse_string_object(R"({"a": "1",})"));
    CHECK_THROWS(json::parse_string_object(R"({"a": "1"} x)"));
    CHECK_THROWS(json::parse_string_object(R"({"a": "\ud83d"})"));
    CHECK_THROWS(json::parse_string_object(R"({"a": "\q"})"));
    CHECK_THROWS(json::parse_string_object("{\"a\": \"unterminated"));
}
