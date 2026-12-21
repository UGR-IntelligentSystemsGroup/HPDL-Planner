#include "hpdl/common/header.hh"
#include "hpdl/parser/papi.hh"
#include "hpdl/domain/domain.hh"

const char * Header::getName(void) const 
{return engine->getDomain()->getMetaName(metaid);};

void Header::setName(const char * n) 
{engine->getDomain()->setMetaName(metaid,n);};

