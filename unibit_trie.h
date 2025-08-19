#pragma once

#include <boost/asio/ip/network_v4.hpp>

#include <optional>

using Prefix = boost::asio::ip::network_v4;

unsigned length(Prefix const& x) {
    return x.prefix_length();
}

inline Prefix truncate(Prefix const& x, unsigned short len) {
    return Prefix{x.network(), len}.canonical();
}

bool bit_at(Prefix const& x, unsigned len) {
    return x.address().to_bytes()[len / 8] & (1 << (len % 8));
}

void common(Prefix const& x, Prefix const& y, unsigned& i) {
    while (bit_at(x, i) == bit_at(y, i) && i < length(x) && i < length(y)) {
        ++i;
    }
}

template <class T>
struct Node {
    std::array<Node*, 2> branches;
    Node* parent;
    Prefix prefix;
    std::optional<T> value;
};

template <class T>
struct DfsIterator {
    using iterator_category = std::forward_iterator_tag;

    struct value_type {
        Prefix const& prefix;
        T& value;

        value_type(Prefix& prefix, T& value) : prefix{prefix}, value{value} {}

        operator std::pair<Prefix, T>() const {
            return std::pair<Prefix, T>{prefix, value};
        }

        value_type& operator=(value_type const& rhs) {
            this->~value_type();
            return *new (this) value_type{rhs};
        }

        bool operator==(value_type const&) const = default;

        bool operator==(std::pair<Prefix, T> const& rhs) const {
            return prefix == rhs.first && value == rhs.second;
        }

        value_type* operator->() {
            return this;
        }
    };

    using reference_type = value_type;

    DfsIterator() : current{nullptr} {}

    reference_type operator*() const {
        return reference_type{current->prefix, current->value.value()};
    }

    value_type operator->() const {
        return reference_type{current->prefix, current->value.value()};
    }

    DfsIterator& operator++() {
        assert(current);
        do {
            if (current->branches[0]) {
                current = current->branches[0];
            } else if (current->branches[1]) {
                current = current->branches[1];
            } else {
                // go up
                while (current->parent && (current->parent->branches[1] == current || !current->parent->branches[1])) {
                    current = current->parent;
                }

                // go up and down
                if (current->parent && current->parent->branches[1] && current->parent->branches[1] != current) {
                    current = current->parent->branches[1];
                } else {
                    current = nullptr;
                }
            }
        } while (current && !current->value);
        return *this;
    }

    bool operator==(DfsIterator const&) const = default;

private:
    template <class>
    friend class Trie;

    explicit DfsIterator(Node<T>* root) : current{root} {
        assert(root);
        if (!current->value) {
            ++*this;
        }
    }

    Node<T>* current;
};

template <class T>
class Trie {
public:
    std::pair<DfsIterator<T>, bool> insert(Prefix const& prefix, T&& value) {
        unsigned len = 0;

        auto node = &root;
        find_leaf(node, len, prefix);
        extend_leaf(node, len, prefix);

        if (node->value) {
            return std::pair{DfsIterator{node}, false};
        } else {
            node->value = std::move(value);
            return std::pair{DfsIterator{node}, true};
        }
    }

    DfsIterator<T> begin() {
        return DfsIterator<T>{&root};
    }

    DfsIterator<T> end() {
        return DfsIterator<T>{};
    }

private:
    /// \post one of: (1) `node` is exact match with `prefix`, (2) `node` is prefix of `prefix` (3) neither.
    void find_leaf(Node<T>*& node, unsigned& l, Prefix const& prefix) {
        while (l < length(prefix) && node->prefix == truncate(prefix, length(node->prefix))) {
            if (auto const branch = node->branches[bit_at(prefix, l)]) {
                l += length(node->prefix);
                node = branch;
            } else {
                break;
            }
        }
    }

    void extend_leaf(Node<T>*& node, unsigned& l, Prefix const& prefix) {
        // (1)
        if (node->prefix == prefix) {
            return;
        }

        auto const current_level = l;
        common(prefix, node->prefix, l); // len of common

        // (2)
        if (l == length(node->prefix)) {
            node = node->branches[bit_at(prefix, l)] = new Node{
                    .branches = {},
                    .parent = node,
                    .prefix = prefix,
                    .value = {},
            };
            return;
        }

        // (3)
        auto const updated_node = new Node{
                .branches = node->branches,
                .parent = node,
                .prefix = node->prefix,
                .value = node->value,
        };

        node->prefix = truncate(prefix, l);
        node->value = {};
        node->branches[bit_at(node->prefix, l)] = updated_node;
        node->branches[bit_at(prefix, l)] = new Node{
                .branches = {},
                .parent = node,
                .prefix = prefix,
                .value = {},
        };

        // todo
    }

private:
    Node<T> root{};
};
