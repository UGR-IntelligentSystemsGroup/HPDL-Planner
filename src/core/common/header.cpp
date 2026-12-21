#include "core/common/header.hh"
#include "input/papi.hh"
#include "core/domain/domain.hh"

const char * Header::getName(void) const 
{return engine->getDomain()->getMetaName(metaid);};

void Header::setName(const char * n) 
{engine->getDomain()->setMetaName(metaid,n);};

