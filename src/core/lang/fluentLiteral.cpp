#include "core/lang/fluentLiteral.hh"
#include "core/lang/function.hh"
#include "bindings/python/pyDefFunction.hh"
#include "core/domain/domain.hh"
#include "core/common/constantsymbol.hh"

void FluentLiteral::printEvaluable(ostream * os, int indent) const
{
    string s(indent,' ');

    *os << s;
    headerPrint(os);
}

void FluentLiteral::toxmlEvaluable(XmlWriter * writer) const {
    writer->startTag("function")
    ->addAttrib("name",getName());

    for_each(parameters.begin(),parameters.end(),ToXMLKey(writer, engine));

    writer->endTag();
}

pkey FluentLiteral::compGetTermId(const char * name) const
{
    keylistcit i = searchTermName(name);
    if(i != parameters.end())
        return (*i);
    else
        return make_pair(-1,-1);
};

bool FluentLiteral::compHasTerm(int id) const
{
    return searchTermId(id) != parameters.end();
}

void FluentLiteral::compRenameVars(Unifier * u, VUndo * undo)
{
    varRenaming(u,undo);
}

pkey FluentLiteral::eval(const State* sta, const Unifier* u, Function ** f) const {
    // look up the function that corresponds to me in the state
    ISTable_range range2 = sta->getRange(getId());
    for(iscit i = range2.first;i!=range2.second;i++){
        if(equal(parameters.begin(),parameters.end(),(*i).second->getParameters()->begin(),EqualPair(u))){
            if((*i).second->isFunction()){
                pkey ret = ((Function *)(*i).second)->getValue();
                if(f != 0){
                    *f = (Function *) (*i).second;
                }
                return ret;
            }
        }
    }

    LiteralTableRange range = engine->getDomain()->getLiteralRange(getId());
    for(iscit i = range.first;i!=range.second;i++){
        if(unify(engine, getParameters(),(*i).second->getParameters())){
            if((*i).second->isFunction()){
                if(((PyDefFunction *)(*i).second)->isPython()) {
                    // call python so that it evaluates the function.
                    double result=0;
                    if(engine->getAPI()->wpython.exec(((PyDefFunction *)(*i).second)->getCode(),this,u,0,&result)){
                        return make_pair(-1,result);
                    }
                    else
                        return make_pair(INT_MAX,0);
                }
            }
        }
    }

    // no function that unifies was found in the state
    return make_pair(INT_MAX,0);
};


bool FluentLiteral::isType(const Type * t) const{
    // look up the function that corresponds to me in the state
    LiteralTableRange range = engine->getDomain()->getLiteralRange(getId());
    iscit i;
    for(i=range.first;i!=range.second;i++){
    if(unify(engine, getParameters(),(*i).second->getParameters())){
        if((*i).second->isFunction()){
        return ((PyDefFunction *)(*i).second)->isType(t);
        }
    }
    }
    return false;
};

pkey FluentLiteral::evaltp(const State* sta, const Unifier* u, pkey * tp, bool * pol) const {
    // look up the function that corresponds to me in the state
    ISTable_range range2 = sta->getRange(getId());
    for(iscit i = range2.first;i!=range2.second;i++){
        if(equal(parameters.begin(),parameters.end(),(*i).second->getParameters()->begin(),EqualPair(u))){
           if((*i).second->isFunction()){
              pkey ret =  ((Function *)(*i).second)->getValue();
              if(isTimePoint(engine, ret)){
                  if(tp->first != -1){
                      *errStream() << "FluentLiteral:: Error: Two or more time points in the expression are not allowed." << endl;
                      exit(-1);
                  }
                  *tp = ret;
                  return make_pair(-1,0);
              }
              return ret;
          }
       }
    }

    LiteralTableRange range = engine->getDomain()->getLiteralRange(getId());
    for(iscit i = range.first;i!=range.second;i++){
    if(unify(engine, getParameters(),(*i).second->getParameters())){
        if((*i).second->isFunction()){
        if(((PyDefFunction *)(*i).second)->isPython()) {
            // call python so that it evaluates the function.
            double result=0;
            if(engine->getAPI()->wpython.exec(((PyDefFunction *)(*i).second)->getCode(),this,u,0,&result)){
            return make_pair(-1,result);
            }
            else
            return make_pair(INT_MAX,0);
        }
        }
    }
    }

    // no function that unifies was found in the state...
    return make_pair(INT_MAX,0);
};

Evaluable * FluentLiteral::cloneEvaluable(void) const {
    return new FluentLiteral(engine, this);
};

Literal * FluentLiteral::cloneL(void) const
{
    return new FluentLiteral(engine, this);
};

