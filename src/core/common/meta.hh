#ifndef META_HH
#define META_HH   
#include "core/common/constants.hh"
#include "core/common/tag.hh"

using namespace std;

/**
 * This class defines meta-properties that can be used by
 * an action or another element of SIADEX, to include knowledge not necessarily
 * used in the planning process. But useful for, for example, a later 
 * analysis of the resulting plan.
 **/
class Meta{
    public:
	/**
	 * Default constructor.
	 **/
	Meta(void){
	    linenumber = 0;
	    fileid = -1;
	};

	/**
	 * Constructor.
	 * @param n the name the meta-property will have.
	 * @param line The line where the element was declared.
	 * @param file The file where the element was declared.
	 **/
	Meta(const char * n, int line, int file) 
	{name=n; linenumber=line; fileid=file;};

	virtual ~Meta(void) {
	    clear();
	};

	// name of the symbol
	string name;
	// line in which it was defined
	int linenumber;
	// identifier of the file where it was defined
	int fileid;

	virtual void clear(void){
	    for_each(tags.begin(),tags.end(),Delete<Tag>());
	};

	inline void addTag(Tag * t){
	    tags.push_back(t);
	};

	inline int getNumberOfTags(void) const{
	    return tags.size();
	};

	inline const Tag * getTag(int index) const{
	    if(index >= 0 && index < (int) tags.size()){
		return tags[index];
	    }
	    else
		return 0;
	};

	inline tagv_cite getBeginTags(void) const{
	    return tags.begin();
	};

	inline tagv_cite getEndTags(void) const{
	    return tags.end();
	};

	const Tag * getTag(const char * name) const {
	    tagv_cite b, e = tags.end();
	    for(b = tags.begin();b!=e;b++){
		if(strcasecmp(name,(*b)->getName())== 0)
		    return (*b);
	    };
	    return 0;
	};

    protected:
	/**
	 * This vector stores the metatags defined for
	 * a given element.
	 **/
	TagVector tags;
};


/**
 * taskHeaders have their own metainformation structure
 * to store preprocessing information, such as which
 * are the tasks that can satisfy me.
 **/
class MetaTH: public Meta
{
    public:
	vector<Task *> candidates;

	MetaTH(const char * n, int line, int file) 
	    :Meta(n,line,file) {};

	virtual ~MetaTH(void) {
	    candidates.clear();
	};
};

// Some useful typedefs
typedef vector<Meta *> MetaInfo;
typedef MetaInfo::const_iterator metai_cite;
typedef MetaInfo::iterator metai_ite;

#endif /* META_HH */
