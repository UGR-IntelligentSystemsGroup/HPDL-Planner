#include "hpdl/debug/debugger.hh"
#include <sstream>
#include <fstream>
#include <errno.h>
#include "hpdl/htn/task.hh"
#include "hpdl/domain/domain.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/parser/papi.hh"
#include "hpdl/undo/undoChangeValue.hh"
#include "hpdl/planner/causalTable.hh"

/* lector de linea propio (sin readline: sin historial ni autocompletado) */
#include <stdio.h>
#include <string.h>
static char * simple_read_line(const char * prompt)
{
    if(prompt) { fputs(prompt, stdout); fflush(stdout); }
    std::string line;
    int ch;
    while((ch = fgetc(stdin)) != EOF && ch != '\n')
        line += (char) ch;
    if(ch == EOF && line.empty())
        return 0;
    return strdup(line.c_str());
}

bool FLAG_DEBUG=false;
bool FLAG_RDEBUG=false;
Debugger * debugger = 0;
class Engine;
extern int yyparse(Engine * engine, class PAPI * papi);

vector<string> autocompletion;

void Debugger::init(void)
{
    autocompletion.clear();
    autocompletion.push_back("continue");
    autocompletion.push_back("quit");
    autocompletion.push_back("state");
    autocompletion.push_back("help");
    autocompletion.push_back("plan");
    autocompletion.push_back("next");
    autocompletion.push_back("agenda");
    autocompletion.push_back("display");
    autocompletion.push_back("undisplay");
    autocompletion.push_back("plot");
    autocompletion.push_back("exit");
    autocompletion.push_back("set");
    autocompletion.push_back("viewer");
    autocompletion.push_back("dotpath");
    autocompletion.push_back("describe");
    autocompletion.push_back("break");
    autocompletion.push_back("watch");
    autocompletion.push_back("select");
    autocompletion.push_back("causal");
    autocompletion.push_back("enable");
    autocompletion.push_back("disable");
    autocompletion.push_back("eval");
    autocompletion.push_back("apply");
    autocompletion.push_back("verbosity");

    literaltablecit i, e =engine->getDomain()->getEndLiteral();

    for(i=engine->getDomain()->getBeginLiteral(); i != e; i++) {
        autocompletion.push_back((*i).second->getName());
    }

    typetablecit it, et = engine->getDomain()->getEndType();
    for(it=engine->getDomain()->getBeginType(); it != et; it++) {
        autocompletion.push_back((*it)->getName());
    }

    tasktablecit b, ee = engine->getDomain()->getEndTask();
    for(b=engine->getDomain()->getBeginTask(); b != ee; b++) {
        autocompletion.push_back((*b).second->getName());
    }
};

bool StrCmp(const string &s1, const char* s2) 
{
    int len = strlen(s2);
    return strncasecmp(s1.c_str(), s2, len) == 0;
}

/** 
 * Esta funci�n realiza el autorellenado del comando al pulsar TAB en la l�nea
 * de comandos del debugger.
 */
char * command_generator (const char * text,int state)
{
    static int list_index=0;

    if (!state)
        list_index = 0;

    while((list_index < (int) autocompletion.size()) && (list_index >= 0)) {
        if(StrCmp(autocompletion[list_index],text)) {
            return (strdup(autocompletion[list_index++].c_str()));
        }
        list_index++;
    }

    return ((char *)NULL);
}

Debugger::Debugger(Engine * e) : SessionObject(e) {
    next = true;
    nexp = false;
    tmpdir = "./";
    viewerCommand = "/usr/bin/display";
    dotPath = "/usr/bin/dot";
    debugger = this;
    setFReadLine(simple_read_line);
}

Debugger::~Debugger()
{
    if(lexer)
        delete lexer;
    lexer=0;
    dictionary.clear();
    while(displayList.size() >= 0)
    {
        delete displayList[0];
        displayList[0] = 0;
        displayList.erase(displayList.begin());
    }
    while(breakpointList.size() >= 0)
    {
        delete breakpointList[0];
        breakpointList[0] = 0;
        breakpointList.erase(breakpointList.begin());
    }
}


int Debugger::prompt(Plan * plan)
{
    option =-1;
    init();
    bool stop = false;
    if(next)
        stop = true;
    if(nexp && (plan->getStage()==SelectTask))
        stop = true;
    stop = (stop || testBreakpoints(plan->getStage(),plan->getCurrentContext()));
    if(stop)
    {
        cont = false;
        next = false;
        nexp =false;
        this->plan = plan;
        while(!cont && !next && !nexp)
        {
            if(!lexer)
                lexer = new MyLexer(0, 0, engine);
            lexer->switch_streams(preprocessLine(),errStream());
            yyparse(engine, engine->getAPI());
        }

    }
    return option;
}

istream * Debugger::preprocessLine(void){
    istringstream * out = new istringstream();

    for(int i=0; i < (int) displayList.size() && enabledDisplays[i]; i++)
    {
        *errStream() << "Display " << i << "::";
        displayList[i]->print(errStream());
        *errStream() << endl;
        printSymbol(displayList[i]);
    }
    string read="";
    char * cad;
    cad = read_line("debug:> ");
    if(cad)
    {
        read = ":debug: ";
        read +=	+ cad;
        free(cad);
        cad = 0;
    }
    out->str(read);
    return out;
}

void Debugger::printState(void) const
{
    plan->getState()->print(errStream());
}

void Debugger::printAgenda(void) const{
    const VAgenda * agenda = plan->getCurrentAgenda();
    VAgenda::const_iterator kk, jj;

    plan->getTaskNetwork()->printAgenda(errStream(),0,agenda);

    *errStream() << "===========" << endl;
    if(agenda->size() > 0){
        *errStream() << endl << "Not explored (" << agenda->size() << "): ";
        kk = agenda->end();
        for(jj = agenda->begin(); jj != kk; jj++)
            *errStream() << " " << (*jj).first;
        *errStream() <<  endl;
    }
    else{
        *errStream() << "Agenda is empty" << endl;
    }
}

void Debugger::printPlan(void) const
{
    for_each(plan->getCurrentPlan()->begin(),plan->getCurrentPlan()->end(),PrintHead<Task,TaskNetwork>(errStream(),0,plan->getTaskNetwork()));
}

void Debugger::printDisplays(void) const
{
    for(int i=0; i < (int) displayList.size(); i++)
    {
        *errStream() << "Display " << i << "::";
        displayList[i]->print(errStream());
        *errStream() << endl;
    }
}

void Debugger::printLiteral(const LiteralGoal * lg) const{

    // literales del estado que coinciden con mi nombre
    ISTable_range  r = plan->getState()->getRange(lg->getId());
    // axiomas del dominio que coinciden con mi nombre
    AxiomTableRange ra = engine->getDomain()->getAxiomRange(lg->getId());

    bool matching=false;

    iscit i, e;
    axiomtablecit ba, ea;

    if(lg->getPolarity())
    {
        e = r.second;
        for(i = r.first; i != e; i++)
            if((*i).second->getPol()){
                if(unify(engine, (*i).second->getParameters(),lg->getParameters())){
                    matching = true;
                    (*i).second->printL(errStream(),0);
                    *errStream() << endl;
                }
            }

        ea = ra.second;
        for(ba = ra.first; ba!= ea; ba++)
            if(unify(engine, (*ba).second->getParameters(),lg->getParameters())){
                matching = true;
                (*ba).second->print(errStream(),0);
                *errStream() << endl;
            }

        TPlan::const_iterator j, k = plan->getCurrentPlan()->end();
        for(j = plan->getCurrentPlan()->begin(); j != k; j++)
        {
            const Task * t = plan->getTaskNetwork()->getTask(*j);
            if(strcasecmp(t->getName(), lg->getName()) == 0)
            {
                if(unify(engine, t->getParameters(),lg->getParameters()))
                {
                    matching = true;
                    *errStream() << "Found in plan: " << endl;
                    t->print(errStream());
                    *errStream() << endl;
                }
            }
        }

        VAgenda::const_iterator kk, jj;
        kk = plan->getCurrentAgenda()->end();
        for(jj = plan->getCurrentAgenda()->begin(); jj != kk; jj++)
        {
            const Task * t = plan->getTaskNetwork()->getTask((*jj).first);
            if(strcasecmp(t->getName(), lg->getName()) == 0)
            {
                if(unify(engine, t->getParameters(),lg->getParameters()))
                {
                    matching = true;
                    *errStream() << "Found in agenda: " << endl;
                    t->print(errStream());
                    *errStream() << endl;
                }
            }
        }

    }
    else
    {
        e = r.second;
        for(i = r.first;i != e; i++)
            if(unify(engine, (*i).second->getParameters(),lg->getParameters()))
                if(!(*i).second->getPol()){
                    (*i).second->printL(errStream(),0);
                    *errStream() << endl;
                    matching = true;
                }
    }

};

void Debugger::printSymbol(const DisplayElement * de) const
{
    if(de->goal)
        printLiteral((LiteralGoal *) de->goal);
    else{
        if(strcasecmp(de->name.c_str(),"agenda") == 0)
        {
            printAgenda();
            return;
        }
        if(strcasecmp(de->name.c_str(),"plan") == 0)
        { 
            printPlan();
            return;
        }
        if(strcasecmp(de->name.c_str(),"state") == 0)
        {
            printState();
            return;
        }
        if(strcasecmp(de->name.c_str(),"termtable") == 0)
        {
            printTermtable();
            return;
        }
    }
}

void Debugger::displaySymbol(DisplayElement * exp)
{
    displayList.push_back(exp);
    enabledDisplays.push_back(true);
}

void Debugger::printOptions(void) const
{
    if(options)
    {
        vector<string>::const_iterator i,e;
        e = options->end();
        int c = 0;
        for(i = options->begin(); i != e; i++, c++)
        {
            *errStream() << "[" << c << "] " << (*i) << endl;
        }
    }
    else
    {
        *errStream() << "Next task(s) in agenda: ";
        VAgenda::const_iterator i;
        for(i = plan->getCurrentAgenda()->begin(); i != plan->getCurrentAgenda()->end(); i++){
            *errStream() << (*i).first << " ";
        }
        *errStream() << endl;
    }
}

void Debugger::select(int option)
{
    if(options)
    {
        if(option >= 0 && option < (int) options->size())
            this->option = option;
        else
            *errStream() << "Error: Option must be between [0 and " << options->size() << ")." << endl;
    }
    else
    {
        bool find = false;
        for(VAgenda::const_iterator i = plan->getCurrentAgenda()->begin(); !find && i != plan->getCurrentAgenda()->end(); i++)
        {
            if((*i).first == option)
            {
                find = true;
                this->option = option;
            }
        }
        if(!find)
            *errStream() << "Selected task not in agenda." << endl;
    }
}

void Debugger::describeSymbol(DisplayElement * exp)
{
    if(exp->goal){
        LiteralGoal * lg = (LiteralGoal *) exp->goal;
        LiteralTableRange  r = engine->getDomain()->getLiteralRange((engine->getDomain()->ldictionary).find(lg->getName())->second);

        for(literaltablecit i = r.first; i != r.second; i++)
        {
            if(unify(engine, (*i).second->getParameters(),lg->getParameters()))
            {
                // imprimir el literal
                *errStream() << "Found in State: " << endl;
                (*i).second->printL(errStream());
                *errStream() << endl;
            }
        }

        TaskTableRange tr = engine->getDomain()->getTaskRange((engine->getDomain()->ldictionary).find(lg->getName())->second);

        for(tasktablecit k = tr.first; k != tr.second; k++)
        {
            if(unify(engine, (*k).second->getParameters(),lg->getParameters()))
            {
                (*k).second->print(errStream());
                *errStream() << endl;
            }
        }
    }
}

void Debugger::describeSymbol(const char * name)
{
    *errStream() << endl << endl << "Describe " << name << endl;
    LiteralTableRange  r = engine->getDomain()->getLiteralRange((engine->getDomain()->ldictionary).find(name)->second);

    for(literaltablecit i = r.first; i != r.second; i++)
    {
        (*i).second->printL(errStream());
        *errStream() << endl;
    }

    TaskTableRange tr = engine->getDomain()->getTaskRange((engine->getDomain()->ldictionary).find(name)->second);

    for(tasktablecit k = tr.first; k != tr.second; k++)
    {
        (*k).second->print(errStream());
        *errStream() << endl;
    }

    const Type * typ = engine->getDomain()->getType(name);
    if(typ)
    {
        typ->print(errStream());
        *errStream() << endl;
    }
};

void Debugger::undisplay(int index) {
    if(index >= 0  && 0 <= displayList.size()) {
        enabledDisplays[index] = false;
    }
}

void Debugger::display(int index) {
    if(index >= 0 && 0 <= displayList.size()) {
        enabledDisplays[index] = true;
    }
}

void Debugger::setBreakpoint(DisplayElement * exp) {
    breakpointList.push_back(exp);
    enabledBreakpoints.push_back(true);
};

bool Debugger::testBreakpoints(Stage stage,const StackNode * n ){
    int i, s = breakpointList.size();
    for(i=0; i<s; i++){
        if(enabledBreakpoints[i]){
            Unifier u(engine);
            UnifierTable * ut;
            if(breakpointList[i]->goal){
                if((ut = breakpointList[i]->goal->getUnifiers(plan->getState(),&u,true,0))){
                    if(ut && !ut->isEmpty()){
                        *errStream() << "Breakpoint " << i << " reached." << endl;
                        return true;
                    }
                    if(ut)
                        delete ut;
                }
                if(stage == SelectTask){
                    if(breakpointList[i]->goal->isLiteral() && (breakpointList[i]->name.size() == 0)){
                        LiteralGoal * lg = (LiteralGoal *) breakpointList[i]->goal;
                        const Task * father = plan->getTaskNetwork()->getTask(n->taskid);
                        if(father->getId() == lg->getId())
                            if(unify(engine, father->getParameters(),lg->getParameters())){
                                *errStream() << "Breakpoint " << i << " reached." << endl;
                                return true;
                            }
                    }
                }
                else if(stage == SelectUnification){
                    if(breakpointList[i]->goal->isLiteral() && (breakpointList[i]->name.size() > 0)){
                        LiteralGoal * lg = (LiteralGoal *) breakpointList[i]->goal;
                        const Task * father = plan->getTaskNetwork()->getTask(n->taskid);
                        if(father->isCompoundTask() && father->getId() == lg->getId()){
                            const Method * m = (*(n->methods))[n->mpos];
                            if(strcasecmp(m->getName(),breakpointList[i]->name.c_str()) == 0)
                                if(unify(engine, father->getParameters(),lg->getParameters())){
                                    *errStream() << "Breakpoint " << i << " reached." << endl;
                                    return true;
                                }
                        }
                    }
                }
            }
        }
    }
    return false;
};

void Debugger::eval(const Goal * g) const {
    Unifier u(engine);
    UnifierTable * ut;

    if(g){
        *errStream() << "Evaluating: ";
        g->print(errStream());
        *errStream() << endl;
        if((ut = g->getUnifiers(plan->getState(),&u,true,0))){
            if(ut && !ut->isEmpty()){
                ut->print(errStream());
            }
            else
                *errStream() << "No unification" << endl;
            if(ut)
                delete ut;
        }
        else
            *errStream() << "No unification" << endl;
    }
};

struct PrintUndoElementln2
{
    ostream * os;
    PrintUndoElementln2(ostream * o) {os=o;};

    void operator()(const UndoElement * u) const {
        if(u->isUndoChangeValue()) {
            *os << "Changing value of fluent: ";
            u->print(os);
        }
        else
            u->print(os);
        *os << endl;
    };
};

void Debugger::apply(Effect * e) const {
    Unifier u(engine);
    VUndo undo;

    if(e){
        if(e->apply(plan->getModificableState(),&undo,0)){
            PrimitiveTask::commitEffects(plan->getModificableState(),&undo,0);
            for_each(undo.begin(),undo.end(),PrintUndoElementln2(errStream()));
        }
    }
};

void Debugger::disableBreakpoint(int index) {
    if(index >= 0  && 0 <= breakpointList.size()) {
        enabledBreakpoints[index] = false;
    }
}

void Debugger::enableBreakpoint(int index) {
    if(index >= 0 && 0 <= breakpointList.size()) {
        enabledBreakpoints[index] = true;
    }
}


void Debugger::printBreakpoints(void) const
{
    for(int i=0; i < (int) breakpointList.size(); i++)
    {
        *errStream() << "Breakpoint " << i << "::";
        if(enabledBreakpoints[i])
            *errStream() << "<enabled>";
        else
            *errStream() << "<disabled>";
        breakpointList[i]->print(errStream());
        *errStream() << endl;
    }
}

void Debugger::printBreakpoint(int index) const
{
    if(index >= 0 && index < (int) breakpointList.size())
    {
        *errStream() << "Breakpoint " << index << "::";
        breakpointList[index]->print(errStream());
        *errStream() << endl;
    }
}

void Debugger::printTermtable(void) const
{
    engine->getTermTable()->print(errStream());
};

void Debugger::plotPlan(void)
{
    ofstream * tmp = new ofstream();
    tmp->open((tmpdir + "out.dot").c_str(),ios::out);
    if(!tmp->is_open())
    {
        *errStream() << "Unable to open file: " << tmpdir + "out.dot" << "\n";
        return;
    }

    *tmp << "digraph plan {" << endl;

    int counter =0;
    for(tasklistcit i = plan->getTaskNetwork()->getBeginTask(); i!= plan->getTaskNetwork()->getEndTask(); i++)
    {
        if((*i)->isTaskHeader())
        {
            *tmp << "n" << counter << "[label=\"" << (*i)->getName() << "\",color=red]" << endl;
        }
        else if((*i)->isPrimitiveTask())
        {
            *tmp << "n" << counter << "[label=\"" << (*i)->getName() << "\",color=green,shape=box]" << endl;
        }
        counter++;
    }

    int size = plan->getTaskNetwork()->getNumOfNodes();
    for(int k =0; k<size; k++)
        for(int j =0; j<size; j++)
        {
            if( plan->getTaskNetwork()->inmediatelyAfter(k,j))
                *tmp << "n" << k << "->" << "n" << j << endl;
        }

    *tmp << "}";
    delete tmp;

    string command = dotPath + " -Tpng -o" + tmpdir + "out.png " + tmpdir + "out.dot";
    int ret = system(command.c_str());
    command = viewerCommand + " " + tmpdir + "out.png &";
    ret = system(command.c_str());
}

void Debugger::plotCausal(void)
{
    ofstream * tmp = new ofstream();
    tmp->open((tmpdir + "out.dot").c_str(),ios::out);
    if(!tmp->is_open())
    {
        *errStream() << "Unable to open file: " << tmpdir + "out.dot" << "\n";
        return;
    }

    causalTable.plot(tmp);
    delete tmp;

    string command = dotPath + " -Tpng -o" + tmpdir + "out.png " + tmpdir + "out.dot";
    int ret = system(command.c_str());
    command = viewerCommand + " " + tmpdir + "out.png &";
    ret = system(command.c_str());
}

void Debugger::printPredicates(void) const{
    for_each(engine->getDomain()->getBeginLiteral(),engine->getDomain()->getEndLiteral(),PrintL<Literal>(errStream()));
};

void Debugger::printTasks(void) const{
    for_each(engine->getDomain()->getBeginTask(),engine->getDomain()->getEndTask(),PrintHead<Task,TaskNetwork>(errStream()));
};

int Debugger::selectFromAgenda(Plan * p){
    int r = prompt(p);
    if(r == -1)
        return plan->getCurrentAgenda()->back().first;
    else return r;
};

int Debugger::selectTask(Plan * p){
    int r = prompt(p);
    if (r == -1)
        return options->size() -1;
    else
        return r;
};

int Debugger::selectMethod(Plan * p){
    int r= prompt(p);
    if (r == -1)
        return 0;
    else
        return r;
};

int Debugger::selectUnification(Plan * p) {
    int r = prompt(p);
    if (r== -1)
        return 0;
    else
        return r;
};


