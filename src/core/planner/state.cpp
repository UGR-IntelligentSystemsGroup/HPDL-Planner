#include "core/planner/state.hh"
#include "core/lang/goals/goal.hh"
#include "core/lang/effects/literaleffect.hh"




void State::print(ostream * out) const {
    for_each(Literaltable.begin(),Literaltable.end(),PrintL<Literal>(out,0));
}

void State::deleteAll(void)
{
    Literaltable.clear();
}

State::~State(void)
{
    deleteAll();
}

isit State::addLiteral(Literal * symbol)
{
    return Literaltable.insert(ISTable::value_type(symbol->getId(),symbol));
}


ISTable_range State::getRange(int id) const {
    return Literaltable.equal_range(id);
}





struct CopiaTLiteral{
    CopiaTLiteral(ISTable * container){
	this->container = container;
    };

    void operator()(const std::pair<const int, Literal*>& element){
	container->insert(make_pair(element.first,element.second->cloneL()));
    };

    ISTable * container;
};

State * State::clone(void) const{
    State * s = new State();
    for_each(Literaltable.begin(),Literaltable.end(),CopiaTLiteral(&(s->Literaltable)));
    return s;
}

