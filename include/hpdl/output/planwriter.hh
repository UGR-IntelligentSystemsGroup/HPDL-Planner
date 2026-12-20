#ifndef HPDL_OUTPUT_PLANWRITER_HH
#define HPDL_OUTPUT_PLANWRITER_HH

#include <ostream>
#include <string>

class Plan;

/**
 * Snapshot of the statistics the planner collects for a solved plan.
 *
 * The struct is the second half of the PlanWriter input: it carries what the
 * planner knows about the search, already extracted from Plan so that a writer
 * does not need to reach into planner internals.
 */
struct PlanStatistics {
    int primitives;
    int inlines;
    long long planning_ticks;
    int nodes;
    int expansions;
    int inferences;
    double planning_time_seconds;
};

/**
 * Output port: renders a solved plan (plus its statistics) on a stream.
 *
 * Adapters:
 *  - TextPlanWriter : the classic `:action (...) start: .. end: ..` lines
 *  - XmlPlanWriter  : the `-x` XML document
 *  - JsonPlanWriter : a plain JSON encoding of the actions and statistics
 *
 * A writer never searches: it only formats what Plan exposes.
 */
class PlanWriter {
    public:
        virtual ~PlanWriter(void) {}

        /**
         * Writes the plan in this adapter's format on `os`.
         * @param plan  a solved plan
         * @param stats statistics of the search that produced `plan`
         * @param os    destination stream
         */
        virtual void write(Plan * plan, const PlanStatistics & stats, std::ostream * os) = 0;

        /** Human readable format name ("text", "xml", "json"). */
        virtual const char * name(void) const = 0;
};

/**
 * Plain text adapter: the historical stdout / `-o` format
 * (`:action (...)` lines, `start:`/`end:` when the domain is timed).
 */
class TextPlanWriter : public PlanWriter {
    public:
        virtual void write(Plan * plan, const PlanStatistics & stats, std::ostream * os);
        virtual const char * name(void) const { return "text"; }
};

/**
 * XML adapter: the historical `-x` document (plan + statistics, optional
 * temporal network). Formatting is the one of hpdl/parser/xmlwriter.
 */
class XmlPlanWriter : public PlanWriter {
    public:
        virtual void write(Plan * plan, const PlanStatistics & stats, std::ostream * os);
        virtual const char * name(void) const { return "xml"; }
};

/**
 * JSON adapter: a plain encoding of the plan actions (`name`, `parameters`,
 * and `start`/`end` when the plan is timed) plus the search statistics.
 */
class JsonPlanWriter : public PlanWriter {
    public:
        virtual void write(Plan * plan, const PlanStatistics & stats, std::ostream * os);
        virtual const char * name(void) const { return "json"; }
};

/**
 * Builds the adapter selected by the CLI output flags.
 * Accepted names: "text", "xml", "json". Returns 0 for an unknown name.
 * The caller owns the returned writer.
 */
PlanWriter * createPlanWriter(const std::string & format);

#endif
