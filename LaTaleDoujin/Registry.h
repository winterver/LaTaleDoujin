#pragma once
#include <tuple>
#include <vector>
#include <type_traits>
#include <cstddef>
#include <cstdint>

class SparseSet
{
public:
    void Insert(int id, int index) {
        if (id >= Sparse.size()) {
            Sparse.resize(id + 1, nil);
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
        Sparse[id] = nil;
        return index;
    }

    bool Contains(int id) const
    {
        if (id >= Sparse.size()) return false;
        return Sparse[id] != nil;
    }

private:
    static constexpr int nil = -1;
    std::vector<int> Sparse;
    std::vector<int> Dense;
};

template<class T>
class ComponentSet
{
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

private:
    SparseSet Map;
    std::vector<T> Components;
};

template<class... Ts>
class Registry2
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
            Signs[id] = nil;
            Reusable.push_back(id);
            (Remove<Ts>(id), ...);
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
            std::get<ComponentSet<T>>(Sets)
                .Add(id, std::forward<Args>(args)...);
            return true;
        }
        return false;
    }

    template<class T>
    bool Remove(int id)
    {
        if (Unregister<T>(id))
        {
            std::get<ComponentSet<T>>(Sets)
                .Remove(id);
            return true;
        }
        return false;
    }

    template<class T>
    bool Has(int id)
    {
        if (!Exists(id)) return false;
        return Signs[id] & GetBit<T>();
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
    static constexpr std::size_t GetBit()
    {
        return 1 << Index<T, Ts...>::value;
    }

    template<class T>
    bool Register(int id)
    {
        if (Has<T>(id))
        {
            return false;
        }
        Signs[id] |= GetBit<T>();
        return true;
    }

    template<class T>
    bool Unregister(int id)
    {
        if (Has<T>(id))
        {
            Signs[id] &= ~GetBit<T>();
            return true;
        }
        return false;
    }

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
