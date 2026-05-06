#pragma once

#include <iostream>
#include <utility>

struct DefaultSetter
{
    template <typename T>
    void operator()(T& old_val, const T& new_val) const { old_val = new_val; }

    template <typename T>
    void operator()(T& old_val, T&& new_val) const { old_val = std::move(new_val); }
};

template <typename T, typename Setter = DefaultSetter>
class property
{
    T value{};
    [[no_unique_address]] Setter on_set{};

public:
    property() = default;
    property(T initial) : value(std::move(initial)) {}
    // Reading: implicit conversion to const T&
    operator const T&() const { return value; }

    // Writing: assignment operators on the property itself
    property& operator=(const T& new_val)
    {
        on_set(value, new_val);
        return *this;
    }

    property& operator=(T&& new_val)
    {
        on_set(value, std::move(new_val));
        return *this;
    }

    friend std::ostream& operator<<(std::ostream& os, const property& p)
    {
        return os << p.value;
    }
};
