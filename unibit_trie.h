#pragma once

#include <boost/asio/ip/network_v4.hpp>

#include <optional>
#include <sstream>
#include <string>

using Prefix = boost::asio::ip::network_v4;

unsigned length(Prefix const& x) {
    return x.prefix_length();
}

inline Prefix truncate(Prefix const& x, unsigned short len) {
    return Prefix{x.network(), len}.canonical();
}

bool bit_at(Prefix const& x, unsigned pos) {
    return x.address().to_bytes()[pos / 8] & (1 << (7 - pos % 8));
}

unsigned common(Prefix const& x, Prefix const& y) {
    unsigned i = 0;
    while (i < length(x) && i < length(y) && bit_at(x, i) == bit_at(y, i)) {
        ++i;
    }
    return i;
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

        value_type(Prefix& prefix, T& value)
                : prefix{prefix}
                , value{value} {
        }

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

    DfsIterator()
            : current{nullptr} {
    }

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

    explicit DfsIterator(Node<T>* root)
            : current{root} {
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
        auto node = &root;
        find_leaf(node, prefix);
        extend_leaf(node, prefix);

        if (node->value) {
            return std::pair{DfsIterator{node}, false};
        } else {
            node->value = std::move(value);
            return std::pair{DfsIterator{node}, true};
        }
    }

    DfsIterator<T> match_longest(Prefix const& prefix) noexcept {
        auto node = &root;
        Node<T>* longest = nullptr;
        find_leaf(node, prefix, [&](auto node) {
            if (node->value) {
                longest = node;
            }
        });
        if (node->value && node->prefix == prefix) {
            return DfsIterator<T>{node};
        } else if (longest) {
            return DfsIterator<T>{longest};
        } else {
            return end();
        }
    }

    DfsIterator<T> begin() {
        return DfsIterator<T>{&root};
    }

    DfsIterator<T> end() {
        return DfsIterator<T>{};
    }

    std::string ascii_string(DfsIterator<T> const& it) const {
        return ascii_string(it.current);
    }

    std::string ascii_string() const {
        return ascii_string(&root);
    }

private:
    std::string ascii_string(Node<T> const* current) const {
        // todo: use │ └── ├──

        std::ostringstream oss;
        size_t depth{0};

        while (current) {
            oss << std::string(depth, '\t');
            oss << "|--" << current->prefix.to_string();
            if (current->value) {
                oss << " -> " << *current->value;
            }

            oss << "\n";

            if (current->branches[0]) {
                current = current->branches[0];
                ++depth;
            } else if (current->branches[1]) {
                current = current->branches[1];
                ++depth;
            } else {
                // go up
                while (current->parent && (current->parent->branches[1] == current || !current->parent->branches[1])) {
                    current = current->parent;
                    --depth;
                }

                // go up and down
                if (current->parent && current->parent->branches[1] && current->parent->branches[1] != current) {
                    current = current->parent->branches[1];
                } else {
                    current = nullptr;
                }
            }
        }

        return oss.str();
    }

private:
    struct Noop {
        void operator()(auto&&) {
        }
    };
    /// \post one of: (1) `node` is exact match with `prefix`, (2) `node` is prefix of `prefix` (3) `prefix` is prefix
    /// of `node` (4) neither
    template <class F = Noop>
    void find_leaf(Node<T>*& node, Prefix const& prefix, F&& on_each = Noop{}) {
        while (length(node->prefix) < length(prefix) && node->prefix == truncate(prefix, length(node->prefix))) {
            on_each(node);
            if (auto const branch = node->branches[bit_at(prefix, length(node->prefix))]) {
                node = branch;
            } else {
                break;
            }
        }
    }

    /// \note we refer to the post conditions of `find_leaf`
    void extend_leaf(Node<T>*& node, Prefix const& prefix) {
        // (1)
        if (node->prefix == prefix) {
            return;
        }

        auto const l = common(prefix, node->prefix);

        // (2)
        if (l == length(node->prefix)) {
            auto const new_node = new Node{
                    .branches = {},
                    .parent = node,
                    .prefix = prefix,
                    .value = {},
            };
            node->branches[bit_at(prefix, l)] = new_node;
            node = new_node;
            return;
        }

        // (3) or (4)

        auto const new_node = new Node{
                .branches = {},
                .parent = node->parent,
                .prefix = truncate(prefix, l),
                .value = {},
        };

        if (node->parent) {
            auto const b = bit_at(node->prefix, length(node->parent->prefix));
            node->parent->branches[b] = new_node;
        }

        node->parent = new_node;

        new_node->branches[bit_at(node->prefix, l)] = node;

        if (l == length(prefix)) { // (3)
            node = new_node;
        } else { // (4)
            node = new_node->branches[bit_at(prefix, l)] = new Node{
                    .branches = {},
                    .parent = new_node,
                    .prefix = prefix,
                    .value = {},
            };
        }
    }

private:
    Node<T> root{};
};
