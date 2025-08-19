#include "unibit_trie.h"

#include <catch2/catch_all.hpp>

using namespace boost::asio::ip;
using namespace std;

namespace Catch {

template <>
struct StringMaker<pair<Prefix, int>> {
    static string convert(pair<Prefix, int> const& value) {
        std::stringstream oss;
        oss << "(" << value.first << ", " << value.second << ")";
        return oss.str();
    }
};

} // namespace Catch

TEST_CASE("insert") {
    Trie<int> trie;
    auto const [it, inserted] = trie.insert(make_network_v4("0.0.0.0/0"), 1);
    REQUIRE(inserted);
    REQUIRE(!trie.insert(make_network_v4("0.0.0.0/0"), 1).second);
}

TEST_CASE("iter") {
    Trie<int> trie;
    auto const [it, inserted] = trie.insert(make_network_v4("0.0.0.0/0"), 1);
    REQUIRE(inserted);

    SECTION("iteration order and content") {
        vector<pair<Prefix, int>> vals;
        copy(trie.begin(), trie.end(), back_inserter(vals));
        vector<pair<Prefix, int>> expected{pair{make_network_v4("0.0.0.0/0"), 1}};
        REQUIRE(vals == expected);
    }

    SECTION("change the value through an iterator") {
        vector<DfsIterator<int>::value_type> vals;
        copy(trie.begin(), trie.end(), back_inserter(vals));
        vals[0].value = 2;
        REQUIRE(it->value == 2);
    }

    SECTION("more complext tree structure") {
        trie.insert(make_network_v4("1.0.0.0/8"), 2);
        trie.insert(make_network_v4("1.1.0.0/16"), 3);
        trie.insert(make_network_v4("1.1.0.0/24"), 4);
        trie.insert(make_network_v4("1.1.1.0/24"), 5);

        vector<pair<Prefix, int>> vals;
        copy(trie.begin(), trie.end(), back_inserter(vals));
        vector<pair<Prefix, int>> expected{
            pair{make_network_v4("0.0.0.0/0"), 1},
            pair{make_network_v4("1.0.0.0/8"), 2},
            pair{make_network_v4("1.1.0.0/16"), 3},
            pair{make_network_v4("1.1.0.0/24"), 4},
            pair{make_network_v4("1.1.1.0/24"), 5},
        };

        REQUIRE(vals == expected);
    }
}
