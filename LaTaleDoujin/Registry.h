#pragma once
#include <tuple>
#include <vector>
#include <type_traits>
#include <algorithm>
#include <ranges>
#include <cstddef>
#include <cstdint>

#define CONTAINS 0

class SparseSet
{
    template<class... Ts>
    friend class Registry0;

    template<class T>
    friend class ComponentSet;

public:
    void Insert(int id, int index) {
        if (id >= Sparse.size()) {
#if CONTAINS
            Sparse.resize(id + 1, nil);
#else
            Sparse.resize(id + 1);
#endif
        }
        Sparse[id] = index;
        if (index >= Dense.size()) {
            Dense.resize(index + 1);
        }
        Dense[index] = id;
    }

    int Remove(int id) {
        int index = Sparse[id];
        int last = Dense.back();
        Dense[index] = last;
        Dense.pop_back();
        Sparse[last] = index;
#if CONTAINS
        Sparse[id] = nil;
#endif
        return index;
    }

#if CONTAINS
    bool Contains(int id) const
    {
        if (id >= Sparse.size()) return false;
        return Sparse[id] != nil;
    }
#endif

private:
#if CONTAINS
    static constexpr int nil = -1;
#endif
    std::vector<int> Sparse;
    std::vector<int> Dense;
};

#undef CONTAINS

template<class T>
class ComponentSet
{
    template<class... Ts>
    friend class Registry0;

public:
    template<class... Args>
    void Add(int id, Args&&... args)
    {
        Components.emplace_back(std::forward<Args>(args)...);
        Map.Insert(id, Components.size() - 1);
    }

    void Remove(int id) {
        int index = Map.Remove(id);
        std::swap(Components[index], Components.back());
        Components.pop_back();
    }

    T& Get(int id) {
        return Components[Map.Sparse[id]];
    }

private:
    SparseSet Map;
    std::vector<T> Components;
};

template<class... Ts>
class Registry0
{
public:
    int New()
    {
        if (Reusable.size())
        {
            int id = Reusable.back();
            Reusable.pop_back();
            Signs[id] = 0;
            return id;
        }
        Signs.push_back(0);
        return Signs.size() - 1;
    }

    bool Delete(int id)
    {
        if (Exists(id))
        {
            (Remove<Ts>(id), ...);
            Reusable.push_back(id);
            Signs[id] = nil;
            return true;
        }
        return false;
    }

    bool Exists(int id)
    {
        return id < Signs.size() && Signs[id] != nil;
    }

    template<class T, class... Args>
    bool Add(int id, Args&&... args)
    {
        if (Register<T>(id))
        {
            SetOf<T>().Add(id, std::forward<Args>(args)...);
            return true;
        }
        return false;
    }

    template<class T>
    bool Remove(int id)
    {
        if (Unregister<T>(id))
        {
            SetOf<T>().Remove(id);
            return true;
        }
        return false;
    }

    template<class T>
    bool Has(int id)
    {
        if (!Exists(id)) return false;
        return Signs[id] & BitOf<T>;
    }

    template<class T>
    T& Get(int id)
    {
        return SetOf<T>().Get(id);
    }

    template<class... Ts2>
    auto View(std::uint64_t exmask = 0)
    {
        std::uint64_t mask = (BitOf<Ts2> | ...);

        auto denses = { &SetOf<Ts2>().Map.Dense... };
        auto driver = *std::ranges::min_element(denses,
            [] (auto a, auto b) { return a->size() < b->size(); });

        return (*driver)
            | std::views::filter([this, mask] (int id) { return (Signs[id] & mask) == mask; })
            | std::views::filter([this, exmask] (int id) { return !(Signs[id] & exmask); });
    }

private:
    template <class T, class... Ts2>
    struct Index;

    template <class T, class... Ts2>
    struct Index<T, T, Ts2...>
        : std::integral_constant<std::size_t, 0> {};

    template <class T, class U, class... Ts2>
    struct Index<T, U, Ts2...>
        : std::integral_constant<std::size_t,
            1 + Index<T, Ts2...>::value> {};

    template<class T>
    static constexpr std::uint64_t BitOf =
        (1 << Index<T, Ts...>::value);

    template<class T>
    bool Register(int id)
    {
        if (Has<T>(id))
        {
            return false;
        }
        Signs[id] |= BitOf<T>;
        return true;
    }

    template<class T>
    bool Unregister(int id)
    {
        if (Has<T>(id))
        {
            Signs[id] &= ~BitOf<T>;
            return true;
        }
        return false;
    }

    template<class T>
    ComponentSet<T>& SetOf()
    {
        return std::get<ComponentSet<T>>(Sets);
    }

public:
    template<class... Ts2>
    static constexpr std::uint64_t Exclude = (BitOf<Ts2> | ...);

private:
    static constexpr int N = sizeof...(Ts);
    static_assert(N >= 1 && N <= 63, "Too many components. Max = 63.");

    using Sign = std::conditional_t<
        (N < 8),  std::int8_t,
        std::conditional_t<
            (N < 16), std::int16_t,
            std::conditional_t<
                (N < 32), std::int32_t,
                std::int64_t
            >
        >
    >;

    static constexpr Sign nil = -1;
    std::vector<Sign> Signs;
    std::vector<int> Reusable;
    std::tuple<ComponentSet<Ts>...> Sets;
};

// TODO: Embed generation number in id
