#include "unibit_trie.h"

#include <catch2/catch_all.hpp>

#include <deque>
#include <fstream>
#include <iostream>
#include <random>

using namespace boost::asio::ip;
using namespace std;

namespace Catch {

template <class T1, class T2>
struct StringMaker<pair<T1, T2>> {
    static string convert(pair<T1, T2> const& value) {
        std::stringstream oss;
        oss << "(" << value.first << ", " << value.second << ")";
        return oss.str();
    }
};

template <>
struct StringMaker<Prefix> {
    static string convert(Prefix const& value) {
        std::stringstream oss;
        oss << value;
        return oss.str();
    }
};

template <class T>
struct StringMaker<optional<T>> {
    static string convert(optional<T> const& x) {
        if (x.has_value())
            return StringMaker<T>::convert(*x);
        else
            return "None";
    }
};

template <class T>
struct StringMaker<DfsIterator<T>> {
    static string convert(DfsIterator<T> const& x) {
        if (x != DfsIterator<T>{})
            return StringMaker<Prefix>::convert(x->prefix);
        else
            return "End";
    }
};

} // namespace Catch

void read_ipv4(Trie<unsigned>& trie, std::deque<int>& storage) {
    using namespace std;
    std::ifstream file{"uniq_pfx_asn_dfz.csv"};
    assert(!!file);
    for (auto const& [_, x] :
         views::enumerate(
                 std::ranges::subrange(std::istream_iterator<std::string>(file), std::istream_iterator<std::string>())
                 | std::views::transform([](auto const& x) {
                       auto const v = static_cast<std::string_view>(x);
                       auto const e1 = v.find(',');
                       auto const e2 = v.find(',', e1 + 1);
                       unsigned len;
                       if (std::from_chars(&v[e1 + 1], &v[e2 - e1 + 1], len).ec != std::errc{}) {
                           throw std::runtime_error{"failed to parse the prefix len"};
                       }
                       return make_network_v4(make_address_v4(v.substr(0, e1)), len);
                   }))
#ifndef __OPTIMIZE__
                 | views::take(50'000)
#endif

    ) {
        if (auto const [it, inserted] = trie.insert(x, storage.size()); inserted) {
            storage.push_back(0);
        } else {
            REQUIRE(x == it->prefix);
        }
    }
}

TEST_CASE("insert") {
    Trie<int> trie;
    auto const [it, inserted] = trie.insert(make_network_v4("0.0.0.0/0"), 1);
    REQUIRE(inserted);
    REQUIRE(!trie.insert(make_network_v4("0.0.0.0/0"), 1).second);
}

TEST_CASE("iter") {
    Trie<int> trie;

    SECTION("calculated") {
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

        SECTION("more complex tree structure") {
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

        SECTION("ascii_string") {
            trie.insert(make_network_v4("1.0.0.0/8"), 2);
            trie.insert(make_network_v4("1.1.0.0/16"), 3);
            trie.insert(make_network_v4("1.1.0.0/24"), 4);
            trie.insert(make_network_v4("1.1.1.0/32"), 8);
            trie.insert(make_network_v4("1.1.1.1/32"), 9);
            trie.insert(make_network_v4("0.1.0.0/16"), 6);
            REQUIRE(trie.ascii_string(trie.begin()) == R"(
|--0.0.0.0/0 -> 1
	|--0.0.0.0/7
		|--0.1.0.0/16 -> 6
		|--1.0.0.0/8 -> 2
			|--1.1.0.0/16 -> 3
				|--1.1.0.0/23
					|--1.1.0.0/24 -> 4
					|--1.1.1.0/31
						|--1.1.1.0/32 -> 8
						|--1.1.1.1/32 -> 9
)"sv.substr(1));
        }
    }

    SECTION("fuzz") {
        Trie<unsigned> trie;
        std::deque<int> storage;
        read_ipv4(trie, storage);
        for (auto [x, y] : trie) {
            storage[y]++;
        }

        INFO("trie = " << trie.ascii_string(trie.begin()));

        for (auto const i : views::iota(0ull, storage.size())) {
            INFO("index = " << i);
            REQUIRE(storage[i] == 1);
        }
    }
}

TEST_CASE("the new prefix becomes the prefix of an existing one", "[regression]") {
    Trie<unsigned> trie;
    trie.insert(make_network_v4("106.120.104.0/24"), 1);
    trie.insert(make_network_v4("106.120.96.0/19"), 2);
    REQUIRE(trie.ascii_string() == R"(
|--0.0.0.0/0
	|--106.120.96.0/19 -> 2
		|--106.120.104.0/24 -> 1
)"sv.substr(1));
}

TEST_CASE("match longest") {
    Trie<unsigned> trie;
    SECTION("basic") {
        trie.insert(make_network_v4("106.120.10.0/24"), 1);
        trie.insert(make_network_v4("106.120.10.1/32"), 2);
        auto const it = trie.match_longest(make_network_v4("106.120.10.2/32"));
        REQUIRE(it != trie.end());
        REQUIRE(it->value == 1);
    }
    SECTION("fuzz") {
        std::mt19937 pseudo;
        std::uniform_int_distribution<uint64_t> dist;
        vector<network_v4> standard;

        for (auto _ : views::iota(0, 100)) {
            uint64_t r = dist(pseudo);

            auto raw_ip = r & 0xffffffff;
            r >>= 32;

            int step = 0;
            do {
                step = r & 0b111;
                r >>= 3;
            } while (step == 0 && r != 0);

            for (int i = 1; i <= 32; i += step) {
                auto const super = make_network_v4(address_v4(raw_ip), i).canonical();
                trie.insert(super, 0);
                standard.push_back(super);
            }
        }

        for (auto const& x : standard) {
            if (x.prefix_length() < 2)
                continue;

            auto const sub = make_network_v4(x.network(), x.prefix_length() - 1).canonical();
            auto const it = trie.match_longest(sub);

            optional<network_v4> expected;
            for (uint16_t prefix_length = sub.prefix_length(); !expected && prefix_length != static_cast<uint16_t>(-1);
                 --prefix_length) {
                auto const candidate = make_network_v4(x.network(), prefix_length).canonical();
                for (auto const& net2 : standard)
                    if (net2 == candidate) {
                        expected = candidate;
                        break;
                    }
            }

            INFO(trie.ascii_string());
            INFO("sub = " << sub);
            INFO("expected = " << Catch::Detail::stringify(expected));
            INFO("it = " << Catch::Detail::stringify(it));

            REQUIRE((it != trie.end() == expected.has_value()));
            if (expected)
                REQUIRE(it->prefix == expected);
        }
    }
}
