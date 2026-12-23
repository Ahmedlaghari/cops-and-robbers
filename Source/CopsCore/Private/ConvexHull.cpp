#include "ConvexHull.h"

#include "ArrayStack.h"
#include "MergeSort.h"

namespace cr
{
    DynArray<int> ConvexHull(const DynArray<Point>& points)
    {
        DynArray<int> order;
        for (int i = 0; i < points.Num(); ++i)
        {
            order.Add(i);
        }
        if (order.Num() < 3)
        {
            return order;
        }
        MergeSort(order, [&](int a, int b)
        {
            return points[a].x != points[b].x ? points[a].x < points[b].x : points[a].y < points[b].y;
        });

        // Going left to right gives the bottom half, right to left the top.
        DynArray<int> hull;
        for (int half = 0; half < 2; ++half)
        {
            ArrayStack<int> chain;
            for (int i = 0; i < order.Num(); ++i)
            {
                const int next = order[half == 0 ? i : order.Num() - 1 - i];
                // Going round the outline we must always turn left. If the
                // last corner makes a right turn, it is not on the outline.
                while (chain.Num() >= 2)
                {
                    const int last = chain.Pop();
                    if (Turn(points[chain.Top()], points[last], points[next]) > 0)
                    {
                        chain.Push(last);
                        break;
                    }
                }
                chain.Push(next);
            }
            // The final corner is also the first corner of the other half.
            chain.Pop();

            // The stack comes out backwards, so fill in from the end.
            const int start = hull.Num();
            hull.Resize(start + chain.Num(), 0);
            for (int i = hull.Num() - 1; i >= start; --i)
            {
                hull[i] = chain.Pop();
            }
        }
        return hull;
    }
}
