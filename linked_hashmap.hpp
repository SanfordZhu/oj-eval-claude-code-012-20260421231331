/**
 * implement a container like std::linked_hashmap
 */
#ifndef SJTU_LINKEDHASHMAP_HPP
#define SJTU_LINKEDHASHMAP_HPP

// only for std::equal_to<T> and std::hash<T>
#include <functional>
#include <cstddef>
#include "utility.hpp"
#include "exceptions.hpp"

namespace sjtu {

template<
    class Key,
    class T,
    class Hash = std::hash<Key>,
    class Equal = std::equal_to<Key>
> class linked_hashmap {
public:
    typedef pair<const Key, T> value_type;

private:
    struct Node {
        value_type *data;
        Node *prev, *next;      // for doubly-linked list (insertion order)
        Node *hash_next;        // for bucket chain
        size_t hash_val;

        Node() : data(nullptr), prev(nullptr), next(nullptr), hash_next(nullptr), hash_val(0) {}
        Node(const value_type &v, size_t h)
            : data(new value_type(v)), prev(nullptr), next(nullptr), hash_next(nullptr), hash_val(h) {}
        ~Node() {
            if (data) delete data;
        }
    };

    Node *head;          // sentinel head; head->next is first element, head->prev is last
    size_t sz;
    Node **buckets;
    size_t bucket_count;

    Hash hasher;
    Equal equal;

    static const size_t INIT_BUCKET = 16;

    void init_buckets(size_t n) {
        bucket_count = n;
        buckets = new Node*[bucket_count];
        for (size_t i = 0; i < bucket_count; ++i) buckets[i] = nullptr;
    }

    void rehash(size_t new_count) {
        Node **new_buckets = new Node*[new_count];
        for (size_t i = 0; i < new_count; ++i) new_buckets[i] = nullptr;
        // reinsert existing nodes into the new buckets
        Node *cur = head->next;
        while (cur != head) {
            size_t idx = cur->hash_val % new_count;
            cur->hash_next = new_buckets[idx];
            new_buckets[idx] = cur;
            cur = cur->next;
        }
        delete[] buckets;
        buckets = new_buckets;
        bucket_count = new_count;
    }

    void maybe_rehash() {
        // load factor threshold 1.0
        if (sz > bucket_count) {
            rehash(bucket_count * 2);
        }
    }

    // find node by key; returns nullptr if not found
    Node *find_node(const Key &key) const {
        size_t h = hasher(key);
        size_t idx = h % bucket_count;
        Node *cur = buckets[idx];
        while (cur != nullptr) {
            if (cur->hash_val == h && equal(cur->data->first, key)) {
                return cur;
            }
            cur = cur->hash_next;
        }
        return nullptr;
    }

    // link node before 'pos' in doubly-linked list (used with head as pos to append to end)
    void list_link_before(Node *node, Node *pos) {
        node->prev = pos->prev;
        node->next = pos;
        pos->prev->next = node;
        pos->prev = node;
    }

    void list_unlink(Node *node) {
        node->prev->next = node->next;
        node->next->prev = node->prev;
        node->prev = nullptr;
        node->next = nullptr;
    }

    void bucket_insert(Node *node) {
        size_t idx = node->hash_val % bucket_count;
        node->hash_next = buckets[idx];
        buckets[idx] = node;
    }

    // remove node from bucket chain; returns true if removed
    bool bucket_remove(Node *node) {
        size_t idx = node->hash_val % bucket_count;
        Node *cur = buckets[idx];
        Node *prev = nullptr;
        while (cur) {
            if (cur == node) {
                if (prev) prev->hash_next = cur->hash_next;
                else buckets[idx] = cur->hash_next;
                cur->hash_next = nullptr;
                return true;
            }
            prev = cur;
            cur = cur->hash_next;
        }
        return false;
    }

    void clear_all() {
        Node *cur = head->next;
        while (cur != head) {
            Node *nxt = cur->next;
            delete cur;
            cur = nxt;
        }
        head->next = head;
        head->prev = head;
        for (size_t i = 0; i < bucket_count; ++i) buckets[i] = nullptr;
        sz = 0;
    }

    void copy_from(const linked_hashmap &other) {
        Node *cur = other.head->next;
        while (cur != other.head) {
            Node *new_node = new Node(*(cur->data), cur->hash_val);
            list_link_before(new_node, head);
            bucket_insert(new_node);
            ++sz;
            cur = cur->next;
        }
    }

public:
    class const_iterator;
    class iterator {
        friend class linked_hashmap;
        friend class const_iterator;
    private:
        Node *node;
        const linked_hashmap *container;
    public:
        using difference_type = std::ptrdiff_t;
        using value_type = typename linked_hashmap::value_type;
        using pointer = value_type*;
        using reference = value_type&;
        using iterator_category = std::output_iterator_tag;

        iterator() : node(nullptr), container(nullptr) {}
        iterator(Node *n, const linked_hashmap *c) : node(n), container(c) {}
        iterator(const iterator &other) : node(other.node), container(other.container) {}

        iterator operator++(int) {
            if (node == nullptr || container == nullptr || node == container->head) {
                throw invalid_iterator();
            }
            iterator tmp = *this;
            node = node->next;
            return tmp;
        }
        iterator & operator++() {
            if (node == nullptr || container == nullptr || node == container->head) {
                throw invalid_iterator();
            }
            node = node->next;
            return *this;
        }
        iterator operator--(int) {
            if (node == nullptr || container == nullptr || node->prev == container->head) {
                throw invalid_iterator();
            }
            iterator tmp = *this;
            node = node->prev;
            return tmp;
        }
        iterator & operator--() {
            if (node == nullptr || container == nullptr || node->prev == container->head) {
                throw invalid_iterator();
            }
            node = node->prev;
            return *this;
        }
        value_type & operator*() const {
            if (node == nullptr || container == nullptr || node == container->head) {
                throw invalid_iterator();
            }
            return *(node->data);
        }
        bool operator==(const iterator &rhs) const {
            return node == rhs.node && container == rhs.container;
        }
        bool operator==(const const_iterator &rhs) const {
            return node == rhs.node && container == rhs.container;
        }
        bool operator!=(const iterator &rhs) const {
            return !(*this == rhs);
        }
        bool operator!=(const const_iterator &rhs) const {
            return !(*this == rhs);
        }
        value_type* operator->() const noexcept {
            return node->data;
        }
    };

    class const_iterator {
        friend class linked_hashmap;
        friend class iterator;
    private:
        Node *node;
        const linked_hashmap *container;
    public:
        using difference_type = std::ptrdiff_t;
        using value_type = typename linked_hashmap::value_type;
        using pointer = const value_type*;
        using reference = const value_type&;
        using iterator_category = std::output_iterator_tag;

        const_iterator() : node(nullptr), container(nullptr) {}
        const_iterator(Node *n, const linked_hashmap *c) : node(n), container(c) {}
        const_iterator(const const_iterator &other) : node(other.node), container(other.container) {}
        const_iterator(const iterator &other) : node(other.node), container(other.container) {}

        const_iterator operator++(int) {
            if (node == nullptr || container == nullptr || node == container->head) {
                throw invalid_iterator();
            }
            const_iterator tmp = *this;
            node = node->next;
            return tmp;
        }
        const_iterator & operator++() {
            if (node == nullptr || container == nullptr || node == container->head) {
                throw invalid_iterator();
            }
            node = node->next;
            return *this;
        }
        const_iterator operator--(int) {
            if (node == nullptr || container == nullptr || node->prev == container->head) {
                throw invalid_iterator();
            }
            const_iterator tmp = *this;
            node = node->prev;
            return tmp;
        }
        const_iterator & operator--() {
            if (node == nullptr || container == nullptr || node->prev == container->head) {
                throw invalid_iterator();
            }
            node = node->prev;
            return *this;
        }
        const value_type & operator*() const {
            if (node == nullptr || container == nullptr || node == container->head) {
                throw invalid_iterator();
            }
            return *(node->data);
        }
        bool operator==(const iterator &rhs) const {
            return node == rhs.node && container == rhs.container;
        }
        bool operator==(const const_iterator &rhs) const {
            return node == rhs.node && container == rhs.container;
        }
        bool operator!=(const iterator &rhs) const {
            return !(*this == rhs);
        }
        bool operator!=(const const_iterator &rhs) const {
            return !(*this == rhs);
        }
        const value_type* operator->() const noexcept {
            return node->data;
        }
    };

    linked_hashmap() : sz(0) {
        head = new Node();
        head->next = head;
        head->prev = head;
        init_buckets(INIT_BUCKET);
    }

    linked_hashmap(const linked_hashmap &other) : sz(0) {
        head = new Node();
        head->next = head;
        head->prev = head;
        init_buckets(other.bucket_count);
        copy_from(other);
    }

    linked_hashmap & operator=(const linked_hashmap &other) {
        if (this == &other) return *this;
        clear_all();
        // resize buckets if needed
        if (bucket_count != other.bucket_count) {
            delete[] buckets;
            init_buckets(other.bucket_count);
        }
        copy_from(other);
        return *this;
    }

    ~linked_hashmap() {
        clear_all();
        delete head;
        delete[] buckets;
    }

    T & at(const Key &key) {
        Node *n = find_node(key);
        if (!n) throw index_out_of_bound();
        return n->data->second;
    }
    const T & at(const Key &key) const {
        Node *n = find_node(key);
        if (!n) throw index_out_of_bound();
        return n->data->second;
    }

    T & operator[](const Key &key) {
        Node *n = find_node(key);
        if (n) return n->data->second;
        // insert
        size_t h = hasher(key);
        Node *new_node = new Node(value_type(key, T()), h);
        list_link_before(new_node, head);
        bucket_insert(new_node);
        ++sz;
        maybe_rehash();
        // after rehash, find node again since bucket layout may change (but node pointer is stable)
        return new_node->data->second;
    }

    const T & operator[](const Key &key) const {
        Node *n = find_node(key);
        if (!n) throw index_out_of_bound();
        return n->data->second;
    }

    iterator begin() { return iterator(head->next, this); }
    const_iterator cbegin() const { return const_iterator(head->next, this); }

    iterator end() { return iterator(head, this); }
    const_iterator cend() const { return const_iterator(head, this); }

    bool empty() const { return sz == 0; }
    size_t size() const { return sz; }

    void clear() {
        clear_all();
    }

    pair<iterator, bool> insert(const value_type &value) {
        Node *n = find_node(value.first);
        if (n) {
            return pair<iterator, bool>(iterator(n, this), false);
        }
        size_t h = hasher(value.first);
        Node *new_node = new Node(value, h);
        list_link_before(new_node, head);
        bucket_insert(new_node);
        ++sz;
        maybe_rehash();
        return pair<iterator, bool>(iterator(new_node, this), true);
    }

    void erase(iterator pos) {
        if (pos.container != this || pos.node == nullptr || pos.node == head) {
            throw invalid_iterator();
        }
        Node *node = pos.node;
        bucket_remove(node);
        list_unlink(node);
        delete node;
        --sz;
    }

    size_t count(const Key &key) const {
        return find_node(key) ? 1 : 0;
    }

    iterator find(const Key &key) {
        Node *n = find_node(key);
        if (!n) return end();
        return iterator(n, this);
    }
    const_iterator find(const Key &key) const {
        Node *n = find_node(key);
        if (!n) return cend();
        return const_iterator(n, this);
    }
};

}

#endif
