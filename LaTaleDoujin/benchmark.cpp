#include "Registry.h"
#include <stdlib.h>

struct A { };
struct B { };
struct C { };
struct D { };
struct E { };

using Registry = Registry2<A, B, C, D, E>;

int main()
{
    Registry world;
    for (int i = 0; i < 100000; i++)
    {
        int e = world.New();
        world.Add<A>(e);
        world.Add<B>(e);
        world.Add<C>(e);
        world.Add<D>(e);
        world.Add<E>(e);
        world.Delete(e);
    }
    system("pause");
}
