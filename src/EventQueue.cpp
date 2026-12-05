#include "../include/EventQueue.h"
// Constructor
EventQueue::EventQueue() {
    front_ptr = nullptr;
    rear_ptr = nullptr;
    queue_size = 0;
}

// Destructor
EventQueue::~EventQueue() {
    while (front_ptr != nullptr) {
        QueueNode* temp = front_ptr;
        front_ptr = front_ptr->next;
        delete temp;
    }

    rear_ptr = nullptr;
    queue_size = 0;
}

void EventQueue::enqueue(const IoTEvent& event) {
    QueueNode* new_node = new QueueNode(event);

    if (is_empty()) {
        front_ptr = new_node;
        rear_ptr = new_node;
    }
    else {
        rear_ptr->next = new_node;
        rear_ptr = new_node;
    }

    queue_size++;
}

bool EventQueue::dequeue(IoTEvent& event) {
    if (is_empty()) {
        return false;
    }

    QueueNode* temp = front_ptr;

    event = front_ptr->event;

    front_ptr = front_ptr->next;

    if (front_ptr == nullptr) {
        rear_ptr = nullptr;
    }

    delete temp;
    queue_size--;

    return true;
}

bool EventQueue::is_empty() const {
    return queue_size == 0;
}

size_t EventQueue::size() const {
    return queue_size;
}