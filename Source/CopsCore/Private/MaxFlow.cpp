#include "MaxFlow.h"

#include "ArrayStack.h"
#include "RingQueue.h"

namespace cr
{
    FlowNetwork::FlowNetwork(int nodes)
    {
        pipesFrom.Resize(nodes);
    }

    void FlowNetwork::AddPipe(int from, int to, int capacity)
    {
        pipesFrom[from].Add(pipes.Num());
        pipes.Add({to, capacity});
        pipesFrom[to].Add(pipes.Num());
        pipes.Add({from, 0});
    }

    int FlowNetwork::MaxFlow(int source, int sink)
    {
        int flow = 0;
        while (flow < Infinite)
        {
            // BFS for a path with room. arrivedBy[n] is the pipe we used to
            // get to node n.
            DynArray<int> arrivedBy;
            arrivedBy.Resize(pipesFrom.Num(), -1);
            RingQueue<int> queue;
            queue.Push(source);
            while (!queue.IsEmpty() && arrivedBy[sink] == -1)
            {
                const int node = queue.Pop();
                for (const int pipe : pipesFrom[node])
                {
                    const int next = pipes[pipe].to;
                    if (pipes[pipe].room > 0 && arrivedBy[next] == -1 && next != source)
                    {
                        arrivedBy[next] = pipe;
                        queue.Push(next);
                    }
                }
            }
            if (arrivedBy[sink] == -1)
            {
                break;
            }

            // The tightest pipe decides how much fits through the path.
            int amount = Infinite;
            ArrayStack<int> backwards;
            for (int node = sink; node != source; node = pipes[arrivedBy[node] ^ 1].to)
            {
                const int room = pipes[arrivedBy[node]].room;
                amount = room < amount ? room : amount;
                backwards.Push(node);
            }
            DynArray<int> path;
            path.Add(source);
            while (!backwards.IsEmpty())
            {
                path.Add(backwards.Pop());
            }
            paths.Add(std::move(path));
            for (int node = sink; node != source; node = pipes[arrivedBy[node] ^ 1].to)
            {
                pipes[arrivedBy[node]].room -= amount;
                pipes[arrivedBy[node] ^ 1].room += amount;
            }
            flow += amount;
        }
        return flow;
    }

    DynArray<bool> FlowNetwork::ReachableFrom(int source) const
    {
        DynArray<bool> reached;
        reached.Resize(pipesFrom.Num(), false);
        reached[source] = true;
        RingQueue<int> queue;
        queue.Push(source);
        while (!queue.IsEmpty())
        {
            for (const int pipe : pipesFrom[queue.Pop()])
            {
                const int next = pipes[pipe].to;
                if (pipes[pipe].room > 0 && !reached[next])
                {
                    reached[next] = true;
                    queue.Push(next);
                }
            }
        }
        return reached;
    }

    DynArray<bool> FlowNetwork::CanReach(int sink) const
    {
        DynArray<bool> reached;
        reached.Resize(pipesFrom.Num(), false);
        reached[sink] = true;
        RingQueue<int> queue;
        queue.Push(sink);
        while (!queue.IsEmpty())
        {
            for (const int pipe : pipesFrom[queue.Pop()])
            {
                // The twin goes from "before" into the node we came from.
                const int before = pipes[pipe].to;
                if (pipes[pipe ^ 1].room > 0 && !reached[before])
                {
                    reached[before] = true;
                    queue.Push(before);
                }
            }
        }
        return reached;
    }
}
