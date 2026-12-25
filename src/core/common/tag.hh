#ifndef TAG_HH
#define TAG_HH   

#include "core/common/constants.hh"
#include <vector>

using namespace std;

/**
 * This class defines meta-properties that can be used by
 * an action or another SIADEX element, to include knowledge not necessarily
 * used in the planning process. But useful for, for example, a later analysis 
 * of the resulting plan.
 **/
class Tag{
    public:
	/**
	 * Constructor.
	 * @param n the name the meta-property will have.
	 **/
	Tag(const char * n) {name = n;};

	inline const char * getName(void) const {return name.c_str();};

	inline void setName(const char * n) {name = n;};

    protected:
	/// The name of the meta-property
	string name;
};

// Some useful typedefs
typedef vector<Tag *> TagVector;
typedef TagVector::const_iterator tagv_cite;
typedef TagVector::iterator tagv_ite;

#endif /* TAG_HH */
