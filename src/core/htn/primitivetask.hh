#ifndef PRIMITIVETASK_HH
#define PRIMITIVETASK_HH
#include "core/common/constants.hh"
#include "core/lang/literal.hh"
#include "core/lang/goals/goal.hh"
#include "core/htn/task.hh"
#include "core/lang/effects/effect.hh"
#include "core/lang/effects/andEffect.hh"
#include "core/lang/effects/literaleffect.hh"
#include "core/planner/causal.hh"

using namespace std;

extern bool PRINT_NUMBERTYPE;
extern bool PRINT_OBJECTTYPE;
extern bool PRINT_DEFINEDTYPES;

class State;

enum TComparator {EQ_DUR,LEQ_DUR,GEQ_DUR,LESS_DUR,GRE_DUR,EQ_START,LEQ_START,GEQ_START,LESS_START,GRE_START,EQ_END,LEQ_END,GEQ_END,GRE_END,LESS_END};
typedef pair<TComparator,Evaluable*> TCTR;
typedef pair<TComparator, double> ETCTR;
typedef vector<ETCTR> EvaluatedTCs;

class PrimitiveTask: public Task
{
    public:

        /**
        * @brief Constructor
        * @param id is the identifier of the task name.
        * @param mid Is the meta identifier of the task.
        */
        PrimitiveTask(Engine * e, int id, int mid);

        PrimitiveTask(Engine * e, int id, int mid, const KeyList * kl);

        PrimitiveTask(Engine * e, const PrimitiveTask * o);

        /**
        @brief Destructor
        */
        virtual ~PrimitiveTask();

        virtual bool isPrimitiveTask(void) const {return true;};

        /**
        * @brief Makes an exact copy of this object.
        * @description The memory must be freed by the calling function with delete.
        * @author oscar
        */
        virtual Expression * clone(void) const;

        /**
        @brief Prints the object content to the standard output.
        @param os an output stream, the standard output by default.
        */
        virtual void print(ostream * os, int intent=0) const;

        virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

        /**
        * Writes the information about the task into an xml document.
        * @param writer The object to write into.
        **/
        virtual void toxml(XmlWriter * writer) const {toxml(writer,true);};

        virtual void toxml(XmlWriter * writer, bool complete) const;

        virtual void vctoxml(XmlWriter * w) const {toxml(w);};

        virtual void printHead(ostream * os) const;

        void prettyPrint(ostream * os, pair<unsigned int,unsigned int> tpoints, const vector<pair<int,int> > * sched) const;

        void prettyPrintNoDur(ostream * os) const;

        void prettyPrint(ostream * os, pair<unsigned int,unsigned int> tpoints, const vector<pair<time_t,time_t> > * sched) const;

        /**
        @brief Adds a new precondition to the task.
        @description g is added by reference to the object.
        @param g The precondition to add.
        @author oscar
        */
        inline void setPrecondition(Goal * g) {precondition = g;};

        inline Goal * getPrecondition(void) {return precondition;};

        /**
        @brief Adds an effect to the list of effects.
        @param e Pointer to the effect to add.
        */
        inline void setEffect(Effect * e) {effect = e;};

        /**
        * @brief Returns the effect pointed to by the iterator
        */
        inline const Effect * getEffect(void) const {return effect;};

        /**
        * Applies the effects of this primitive task to the given state.
        * @param sta The state on which we will apply the effects.
        * @param undo Vector that will hold the information needed to be able to
        * undo the changes made.
        * @param uf Unifier where we will store the causal links on which
        * some effects depend, for example the when. If it is set
        * to null it will not be taken into account.
        * @return true on success when applying the effects, false in the other
        * case, in which case the changes caused by the
        * application of the effects must be undone and a backtrack performed.
        */
        bool applyEffects(State * sta, VUndo * undo, Unifier * uf);

        /**
        * Applies the effects stored in the undo vector.
        * @param undo Vector containing the effects to apply.
        * @param producer Who will be responsible for the effects.
        */
        static void commitEffects(State * sta, VUndo * undo, const PrimitiveTask * producer);

        virtual pkey getTermId(const char * name) const;

        virtual bool hasTerm(int id) const;

        virtual void renameVars(Unifier * u, VUndo * undo);

        inline void setInline(int v = 2) {inlinet=v;};

        inline bool isInline(void) const {return inlinet==2;};

        inline bool isInlineCut(void) const {return inlinet==1;};

        inline int getInline(void) const {return inlinet;};

        virtual bool isReachable(ostream * err) const;

        virtual bool provides(const Literal * l) const;

        /**
        * Checks whether the action is durative.
        * @return true if the action is durative
        */
        inline bool isDurative(void) const {return tconstraints != 0;};

        inline void setTPoints(unsigned int first, unsigned int second) {tpoints.first = first; tpoints.second = second;};

        inline TPoints getTPoints(void) const {return tpoints;};

        /**
         * Sets the constraints on the duration of the task
         */
        inline void setTConstraints(vector<TCTR> * constraints) {this->tconstraints = constraints;};

        /**
         * Evaluates the expressions contained in the vector of temporal
         * constraints tconstraitns and returns a vector with the operator and
         * the result of the evaluation so it can be added to the STN
         * Free the memory of the returned vector
         * @return null on error
         */
         EvaluatedTCs * evalDurationExp(
                        const State * state,
                        const Unifier * context) const;
    protected:
    /** The precondition of the task, if it has one */
        Goal * precondition;
        /** The effect */
        Effect * effect;
        /** Marks that the task is of inline type */
        int inlinet;

        /**
         * This vector stores the constraints on the duration
         */
        vector<TCTR> * tconstraints;

        /**
        * Index that marks the context in which the effects of this action were applied.
        **/
        int contextIndex;

        TPoints tpoints;

        /**
        * Replaces the variables appearing in the string s with the format by their corresponding
        * constant value.
        **/
        const char * replaceVars(string s, const pair<unsigned int,unsigned int> * tpoints, const vector<pair<time_t,time_t> > * sched) const;
        const char * replaceVars2(string s, const pair<unsigned int,unsigned int> * tpoints, const vector<pair<int,int> > * sched) const;
};

struct CloneVCT
{
    CloneVCT(vector<TCTR> * v) {this->v = v;};
    void operator()(const TCTR & e)
    {
        v->push_back(make_pair(e.first,e.second->cloneEvaluable()));
    };
    vector<TCTR> * v;
};

struct DeleteVCT
{
    void operator()(TCTR & e)
    {
        delete e.second;
        e.second = 0;
    };
};

struct PrintCT
{
    PrintCT(ostream * os, int ind) :s(ind,' ') {this->os = os;};
    void operator()(const TCTR & e)
    {

        bool PRINT_NUMBERTYPE2, PRINT_OBJECTTYPE2, PRINT_DEFINEDTYPES2;

        //We save the old values
        PRINT_NUMBERTYPE2 = PRINT_NUMBERTYPE;
        PRINT_OBJECTTYPE2 = PRINT_OBJECTTYPE;
        PRINT_DEFINEDTYPES2 = PRINT_DEFINEDTYPES;

        //We set the new values
        PRINT_NUMBERTYPE = false;
        PRINT_OBJECTTYPE = false;
        PRINT_DEFINEDTYPES = false;

        switch (e.first){
        case LEQ_DUR:
                *os << s << "(<= ?duration ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case LESS_DUR:
                *os << s << "(< ?duration ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case GRE_DUR:
                *os << s << "(> ?duration ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case EQ_DUR:
                *os << s << "(= ?duration ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case GEQ_DUR:
                *os << s << "(>= ?duration ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case LEQ_START:
                *os << s << "(<= ?start ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case LESS_START:
                *os << s << "(< ?start ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case GRE_START:
                *os << s << "(> ?start ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case EQ_START:
                *os << s << "(= ?start";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case GEQ_START:
                *os << s << "(>= ?start ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case LEQ_END:
                *os << s << "(<= ?end ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case EQ_END:
                *os << s << "(= ?end ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case GEQ_END:
                *os << s << "(>= ?end ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case GRE_END:
                *os << s << "(> ?end ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        case LESS_END:
                *os << s << "(< ?end ";
                e.second->printEvaluable(os,0);
                *os << ")" << endl;
                break;
        }

        //We restore the previous values
        PRINT_NUMBERTYPE = PRINT_NUMBERTYPE2;
        PRINT_OBJECTTYPE = PRINT_OBJECTTYPE2;
        PRINT_DEFINEDTYPES = PRINT_DEFINEDTYPES2;

        };
    ostream * os;
    string s;
};

struct RVCT
{
    RVCT(Unifier * u, VUndo * vu) {this->u = u; this->vu = vu;};
    void operator()(const TCTR & e)
    {
        e.second->compRenameVars(u,vu);
    };

    VUndo * vu;
    Unifier * u;
};

struct PrintCTE
{
    PrintCTE(ostream * os, int ind) :s(ind,' ') {this->os = os;};
    void operator()(const ETCTR & e)
    {
        switch (e.first){
            case LEQ_DUR:
                    *os << s << "(<= ?duration " << e.second << ")" << endl;
                    break;
            case LESS_DUR:
                    *os << s << "(< ?duration " << e.second << ")" << endl;
                    break;
            case GRE_DUR:
                    *os << s << "(> ?duration " << e.second << ")" << endl;
                    break;
            case EQ_DUR:
                    *os << s << "(= ?duration " << e.second << ")" << endl;
                    break;
            case GEQ_DUR:
                    *os << s << "(>= ?duration " << e.second << ")" << endl;
                    break;
            case LEQ_START:
                    *os << s << "(<= ?start " << e.second << ")" << endl;
                    break;
            case LESS_START:
                    *os << s << "(< ?start " << e.second << ")" << endl;
                    break;
            case GRE_START:
                    *os << s << "(> ?start " << e.second << ")" << endl;
                    break;
            case EQ_START:
                    *os << s << "(= ?start " << e.second << ")" << endl;
                    break;
            case GEQ_START:
                    *os << s << "(>= ?start " << e.second << ")" << endl;
                    break;
            case LEQ_END:
                    *os << s << "(<= ?end " << e.second << ")" << endl;
                    break;
            case EQ_END:
                    *os << s << "(= ?end " << e.second << ")" << endl;
                    break;
            case GEQ_END:
                    *os << s << "(>= ?end " << e.second << ")" << endl;
                    break;
            case GRE_END:
                    *os << s << "(> ?end " << e.second << ")" << endl;
                    break;
            case LESS_END:
                    *os << s << "(< ?end " << e.second << ")" << endl;
                    break;
        }
    };
    ostream * os;
    string s;
};

#endif

