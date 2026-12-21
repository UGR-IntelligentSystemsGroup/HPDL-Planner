#ifndef HPDL_SEARCH_HEURISTIC_HH
#define HPDL_SEARCH_HEURISTIC_HH

#include <string>
#include <vector>

class Plan;
class StackNode;

/**
 * Node-evaluation port for future best-first / IDA* strategies.
 *
 * A heuristic scores the current context: estimated cost-to-go from the
 * partial plan to a solution, 0 meaning "no guidance". The depth-first
 * strategy ignores it; it exists so that an informed strategy can be added
 * without touching Plan.
 *
 * Adapters:
 *  - ZeroHeuristic : always 0 (default, no guidance)
 */
class Heuristic {
    public:
        virtual ~Heuristic(void) {}

        /** Short name for diagnostics and for --search configuration ("zero"). */
        virtual const char * name(void) const = 0;

        /** Estimated cost-to-go of the current context; 0 = no guidance. */
        virtual double evaluate(const Plan * plan, const StackNode * context) const = 0;
};

/** Default adapter: no guidance at all. */
class ZeroHeuristic : public Heuristic {
    public:
        virtual const char * name(void) const { return "zero"; }
        virtual double evaluate(const Plan * plan, const StackNode * context) const;
};

/** Heuristic registry/factory by name ("zero"). */
class Heuristics {
    public:
        /**
         * Creates the adapter registered under `name`, or 0 if no heuristic
         * has that name. The caller owns the returned object.
         */
        static Heuristic * create(const std::string & name);

        /** Registered heuristic names in listing order ("zero"). */
        static std::vector<std::string> names(void);
};

#endif
