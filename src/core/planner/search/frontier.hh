#ifndef HPDL_SEARCH_FRONTIER_HH
#define HPDL_SEARCH_FRONTIER_HH

#include <deque>
#include <string>
#include <vector>

class StackNode;

/**
 * Open-list port shared by the search algorithms.
 *
 * A frontier holds the contexts that are still waiting to be expanded. The
 * depth-first strategy does not consume it: its stack is Plan::stack, because
 * that vector is also the context chain the model and Plan's own accessors
 * (getContext, getCurrentAgenda, the decomposition-tree copy) read during the
 * search, and replacing it would put that invariant at risk. The port is the
 * contract future best-first / breadth-first strategies share, with the same
 * LIFO discipline available as a detached adapter (LifoFrontier).
 *
 * Ownership: the adapter returned by Frontiers::create() is heap-allocated;
 * the caller owns it (SearchConfig hands it to Plan, which owns it, see
 * Plan::setFrontier).
 */
class Frontier {
    public:
        virtual ~Frontier(void) {}

        /** Adds a context to the open list. */
        virtual void push(StackNode * node) = 0;

        /** Removes and returns the next context to expand; 0 if empty. */
        virtual StackNode * pop(void) = 0;

        /** True when there is nothing left to expand. */
        virtual bool empty(void) const = 0;

        /** Number of contexts currently waiting in the open list. */
        virtual int size(void) const = 0;
};

/** LIFO frontier: pop returns the most recently pushed context (DFS order). */
class LifoFrontier : public Frontier {
    public:
        virtual void push(StackNode * node);
        virtual StackNode * pop(void);
        virtual bool empty(void) const;
        virtual int size(void) const;

    private:
        std::vector<StackNode *> nodes;
};

/** FIFO frontier: pop returns the oldest pushed context (BFS order). */
class FifoFrontier : public Frontier {
    public:
        virtual void push(StackNode * node);
        virtual StackNode * pop(void);
        virtual bool empty(void) const;
        virtual int size(void) const;

    private:
        std::deque<StackNode *> nodes;
};

/** Frontier registry/factory by name ("lifo", "fifo"). */
class Frontiers {
    public:
        /**
         * Creates the adapter registered under `name`, or 0 if no frontier
         * has that name. The caller owns the returned object.
         */
        static Frontier * create(const std::string & name);

        /** Registered frontier names in listing order ("lifo", "fifo"). */
        static std::vector<std::string> names(void);
};

#endif
