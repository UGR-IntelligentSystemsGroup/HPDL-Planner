/**
 * Frontier adapters (core/planner/search/frontier.hh).
 *
 *  - LifoFrontier : vector-backed, LIFO (the DFS open-list discipline)
 *  - FifoFrontier : deque-backed, FIFO (the BFS open-list discipline)
 *
 * The frontier only stores context pointers; it never frees a node (Plan
 * owns every StackNode it created).
 */
#include "core/planner/search/frontier.hh"

using namespace std;

void LifoFrontier::push(StackNode * node)
{
    nodes.push_back(node);
}

StackNode * LifoFrontier::pop(void)
{
    if (nodes.empty())
        return 0;
    StackNode * node = nodes.back();
    nodes.pop_back();
    return node;
}

bool LifoFrontier::empty(void) const
{
    return nodes.empty();
}

int LifoFrontier::size(void) const
{
    return (int) nodes.size();
}

void FifoFrontier::push(StackNode * node)
{
    nodes.push_back(node);
}

StackNode * FifoFrontier::pop(void)
{
    if (nodes.empty())
        return 0;
    StackNode * node = nodes.front();
    nodes.pop_front();
    return node;
}

bool FifoFrontier::empty(void) const
{
    return nodes.empty();
}

int FifoFrontier::size(void) const
{
    return (int) nodes.size();
}

Frontier * Frontiers::create(const string & name)
{
    if (name == "lifo")
        return new LifoFrontier();
    if (name == "fifo")
        return new FifoFrontier();
    return 0;
}

vector<string> Frontiers::names(void)
{
    vector<string> out;
    out.push_back("lifo");
    out.push_back("fifo");
    return out;
}
