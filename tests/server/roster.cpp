#include "battle/content/roster.hpp"
#include <gtest/gtest.h>
#include <fstream>
#include <nlohmann/json.hpp>

TEST(Roster, SharedConstructionContract) {
    auto r=ember::Roster::load("content/config/roster.json");
    ASSERT_EQ(r.heroes.size(),11);
    ASSERT_EQ(r.cards.size(),673);
    for(const auto& [id,h]:r.heroes) {
        EXPECT_TRUE(r.valid(id,h.deck));
        auto ids=h.deck;
        ids.push_back(ids.front());
        EXPECT_FALSE(r.valid(id,ids,false));
        ids.resize(29);
        EXPECT_FALSE(r.valid(id,ids));
        EXPECT_TRUE(r.valid(id,ids,false));
    }
    const auto data=nlohmann::json::parse(std::ifstream("tests/content/decks.json"));
    for(auto& c:data.at("fixtures")) r.cards[c.at("id").get<int>()]={c.at("classIds"),c.at("limit"),c.at("runes")};
    for(auto& example:data.at("cases")) {
        SCOPED_TRACE(example.at("name").get<std::string>());
        EXPECT_EQ(r.valid(example.at("classId"),example.at("cards"),false),example.at("valid").get<bool>());
    }
}
