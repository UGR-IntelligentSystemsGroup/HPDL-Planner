/**
 * PlanWriter adapters (output port).
 *
 *  - TextPlanWriter : the historical stdout / `-o` format
 *  - XmlPlanWriter  : the historical `-x` document
 *  - JsonPlanWriter : a new plain JSON encoding
 *
 * Text and XML delegate to Plan's existing formatters (printPlan / toxml) so
 * their output stays byte-identical to the old direct printing; plan.cpp no
 * longer prints by itself, main picks a writer and calls write().
 */
#include "hpdl/output/planwriter.hh"
#include "hpdl/planner/plan.hh"
#include "hpdl/htn/tasknetwork.hh"
#include "hpdl/htn/primitivetask.hh"
#include "hpdl/common/termTable.hh"
#include "hpdl/common/term.hh"

#include <iomanip>
#include <sstream>
#include <vector>

using namespace std;

namespace {

/** Escapes a string for JSON (quotes, backslashes and control chars). */
string jsonEscape(const string & in)
{
    ostringstream out;
    for (string::const_iterator i = in.begin(); i != in.end(); i++) {
        unsigned char c = (unsigned char) *i;
        switch (c) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\n': out << "\\n";  break;
            case '\r': out << "\\r";  break;
            case '\t': out << "\\t";  break;
            default:
                if (c < 0x20) {
                    out << "\\u" << hex << setw(4) << setfill('0') << (int) c
                        << dec << setfill(' ');
                } else {
                    out << (char) c;
                }
        }
    }
    return out.str();
}

/** Name of a parameter key as written in the plan (constant/variable/number). */
string jsonParameterName(Plan * plan, pkey k)
{
    if (k.first == -1) {
        ostringstream os;
        os << k.second;
        return os.str();
    }
    TermTable * tt = plan->getTermTable();
    if (!tt)
        return "";
    Term * t = tt->getTerm(k.first);
    if (!t)
        return "";
    return t->getName();
}

/** Plain text of a parameter key, matching the `:action (...)` rendering. */
void printParameter(ostream * os, Plan * plan, pkey k, bool printingNumbers)
{
    if (k.first == -1) {
        if (printingNumbers)
            *os << k.second << " - number ";
        else
            *os << k.second << " ";
    } else {
        TermTable * tt = plan->getTermTable();
        Term * t = tt ? tt->getTerm(k.first) : 0;
        if (t)
            t->print(os);
    }
}

/** Walks the plan in execution order; skips inline actions. */
void collectActions(Plan * plan, const TPlan * actions, const TaskNetwork * tn,
                    vector<const PrimitiveTask *> * out)
{
    if (!actions || !tn)
        return;
    for (TPlan::const_iterator i = actions->begin(); i != actions->end(); i++) {
        const Task * t = tn->getTask((int) *i);
        if (!t || !t->isPrimitiveTask())
            continue;
        const PrimitiveTask * pt = (const PrimitiveTask *) t;
        if (pt->getInline())
            continue;
        out->push_back(pt);
    }
}

} // namespace

void TextPlanWriter::write(Plan * plan, const PlanStatistics & stats, ostream * os)
{
    (void) stats;
    if (!plan || !os)
        return;
    plan->printPlan(os);
}

void XmlPlanWriter::write(Plan * plan, const PlanStatistics & stats, ostream * os)
{
    (void) stats;
    if (!plan || !os)
        return;
    // Historical `-x` call: primitives, no types, temporal network included,
    // no compound tasks, no inlines (see planner.cpp before the port).
    plan->toxml(os, true, false, true);
}

void JsonPlanWriter::write(Plan * plan, const PlanStatistics & stats, ostream * os)
{
    if (!os)
        return;
    ostringstream out;
    out << "{" << endl;

    out << "  \"plan\": [";
    bool first = true;
    if (plan && plan->hasPlan()) {
        const TaskNetwork * tn = plan->getTaskNetwork();
        const TPlan * actions = plan->getPlan();
        vector<const PrimitiveTask *> prim;
        collectActions(plan, actions, tn, &prim);
        bool timed = plan->getDomain() && plan->getDomain()->isTimed();

        for (size_t a = 0; a < prim.size(); a++) {
            const PrimitiveTask * pt = prim[a];
            if (!first)
                out << ",";
            first = false;
            out << endl << "    {" << endl;
            out << "      \"name\": \"" << jsonEscape(pt->getName()) << "\"," << endl;
            out << "      \"parameters\": [";
            for (int p = 0; p < pt->sizep(); p++) {
                if (p)
                    out << ", ";
                out << "\"" << jsonEscape(jsonParameterName(plan, pt->getParameter(p))) << "\"";
            }
            out << "]";
            if (timed) {
                pair<unsigned int, unsigned int> tp = pt->getTPoints();
                pair<time_t, time_t> s = plan->getTimeRef((int) tp.first);
                pair<time_t, time_t> e = plan->getTimeRef((int) tp.second);
                out << "," << endl;
                out << "      \"start\": " << (long long) s.first << "," << endl;
                out << "      \"end\": " << (long long) e.first;
            }
            out << endl << "    }";
        }
        if (!first)
            out << endl << "  ";
    }
    out << "]," << endl;

    out << "  \"statistics\": {" << endl;
    out << "    \"primitives\": " << stats.primitives << "," << endl;
    out << "    \"inlines\": " << stats.inlines << "," << endl;
    out << "    \"nodes\": " << stats.nodes << "," << endl;
    out << "    \"expansions\": " << stats.expansions << "," << endl;
    out << "    \"inferences\": " << stats.inferences << "," << endl;
    out << "    \"planning_time_ticks\": " << stats.planning_ticks << "," << endl;
    out << "    \"planning_time_seconds\": "
        << (stats.planning_time_seconds > 0 ? stats.planning_time_seconds : 0.0)
        << endl;
    out << "  }" << endl;
    out << "}" << endl;

    *os << out.str();
}

PlanWriter * createPlanWriter(const string & format)
{
    if (format == "text")
        return new TextPlanWriter();
    if (format == "xml")
        return new XmlPlanWriter();
    if (format == "json")
        return new JsonPlanWriter();
    return 0;
}
