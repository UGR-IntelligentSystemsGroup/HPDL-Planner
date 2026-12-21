#ifndef HEADER_HH
#define HEADER_HH

using namespace std;

#include "hpdl/common/parameterContainer.hh"

class Header :public ParameterContainer
{
    public:
        /**
          @brief Constructor para la clase header
        */
        Header(Engine * e, int i, int mid) : SessionObject(e), ParameterContainer(e) {id=i;metaid=mid;};

        Header(Engine * e, int i, int mid, const KeyList * v)
            : SessionObject(e), ParameterContainer(e, v) 
        {
	    id = i;
	    metaid = mid;
        };

	Header(Engine * e) : SessionObject(e) {id=-1;metaid=-1;};

	Header(Engine * e, const Header * h) : SessionObject(e), ParameterContainer(e, h) {id= h->getId(); metaid = h->metaid;};

        virtual ~Header(void) {};

        virtual void headerPrint(ostream * os) const
        {
            //*os << "(" << getName() << " [" << getId() << "]";
            *os << "(" << getName();
            for_each(parameters.begin(),parameters.end(),PrintKey(os, engine));
            *os << ")";
        };

	virtual int getId(void) const {return id;};

	virtual void setId(int i) {id = i;};

	virtual int getMetaId(void) const {return metaid;};

	virtual void setMetaId(int i) {metaid = i;};

	virtual const char * getName(void) const;

	virtual void setName(const char * n);

    protected:
	int metaid;
	int id;

};

#endif
