#ifndef CITY_SIM_QUEUE_H
#define CITY_SIM_QUEUE_H

#include <cstddef>

// VIVA NOTE: A queue is first-in, first-out, which matches cars waiting at a signal.
template <typename T>
class Queue {
private:
    struct Node {
        explicit Node(const T& newValue) : value(newValue), next(nullptr) {}

        T value;
        Node* next;
    };

public:
    Queue() : front_(nullptr), rear_(nullptr), count_(0) {}

    // VIVA NOTE: The destructor frees every linked node so the queue releases its memory.
    ~Queue() {
        clear();
    }

    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    Queue(Queue&& other) noexcept
        : front_(other.front_), rear_(other.rear_), count_(other.count_) {
        other.front_ = nullptr;
        other.rear_ = nullptr;
        other.count_ = 0;
    }

    Queue& operator=(Queue&& other) noexcept {
        if (this != &other) {
            clear();
            front_ = other.front_;
            rear_ = other.rear_;
            count_ = other.count_;
            other.front_ = nullptr;
            other.rear_ = nullptr;
            other.count_ = 0;
        }
        return *this;
    }

    // VIVA NOTE: enqueue links a new node at the rear, so adding an item is O(1).
    void enqueue(const T& value) {
        Node* newNode = new Node(value);

        if (rear_ == nullptr) {
            front_ = newNode;
            rear_ = newNode;
        } else {
            rear_->next = newNode;
            rear_ = newNode;
        }

        ++count_;
    }

    // VIVA NOTE: dequeue removes the front node, so serving the oldest item is O(1).
    bool dequeue(T& value) {
        if (front_ == nullptr) {
            return false;
        }

        Node* oldFront = front_;
        value = oldFront->value;
        front_ = front_->next;
        delete oldFront;
        --count_;

        if (front_ == nullptr) {
            rear_ = nullptr;
        }

        return true;
    }

    // VIVA NOTE: front reads the oldest item without removing it in O(1) time.
    bool front(T& value) const {
        if (front_ == nullptr) {
            return false;
        }

        value = front_->value;
        return true;
    }

    // VIVA NOTE: empty and size inspect the queue's stored node count in O(1) time.
    bool empty() const {
        return front_ == nullptr;
    }

    std::size_t size() const {
        return count_;
    }

    // VIVA NOTE: clear deletes each linked node once, so it takes O(n) time.
    void clear() {
        while (front_ != nullptr) {
            Node* oldFront = front_;
            front_ = front_->next;
            delete oldFront;
        }

        rear_ = nullptr;
        count_ = 0;
    }

private:
    Node* front_;
    Node* rear_;
    std::size_t count_;
};

#endif
