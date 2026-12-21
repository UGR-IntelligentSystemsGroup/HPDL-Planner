#include "core/undo/undoCLinks.hh"
#include "core/planner/causalTable.hh"
#include "core/htn/task.hh"

void UndoCLinks::print(ostream * os) const {
    *os <<  "UndoCLinks:: key = " << key << endl;
};

void UndoCLinks::undo(void) {
    causalTable.eraseCausalLinks(key);
};

void UndoCLinks::toxml(XmlWriter * writer) const{
};

