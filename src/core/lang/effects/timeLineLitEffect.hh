#ifndef TIMELINE_LITERALEFFECT_HH
#define TIMELINE_LITERALEFFECT_HH

#include "core/common/constants.hh"
#include "core/lang/effects/literaleffect.hh"

using namespace std;
extern int MAX_THORIZON;
typedef vector<pair<int,int> > VIntervals;
typedef VIntervals::iterator VIite;
typedef VIntervals::const_iterator VIcite;

class TimeLineLiteralEffect : public LiteralEffect 
{
    public:

        /**
          @brief Constructor.
          @param n name of the literal.
          @param p The polarity, positive by default.
         */
        TimeLineLiteralEffect(Engine * e, int id, int mid, bool p=true);

        TimeLineLiteralEffect(Engine * e, int id, int mid, const KeyList * param, bool p);

	TimeLineLiteralEffect(Engine * e, const TimeLineLiteralEffect * le);

        /**
          @brief Destructor
         */
        virtual ~TimeLineLiteralEffect() {};

        /**
        * @brief makes an exact copy to this.
        */
        virtual Expression * clone(void) const;

        virtual Literal * cloneL(void) const;

        /**
        @brief Prints the content of the object.
        @param indent the number of spaces to leave before the string.
        @param os An output stream, standard output by default.
        */
        virtual void print(ostream * os, int indent=0) const;

        virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

        virtual void printL(ostream * os, int indent=0) const {this->print(os,indent);};

        virtual void toxmlL(XmlWriter * writer) const {this->toxml(writer);};

        virtual void toxml(XmlWriter * writer) const;

	/**
	 * Checks whether the literal is timed.
	 */
	virtual bool isTimeLine(void) const {return true;};
	
	/**
	 * Sets the difference between the start and the end of the interval.
	 */
	inline void setInterval(int s, int e) {start = s; duration = (e-s);};

	inline pair<int,int> getInterval(int n=0) const {if(gap <=0) assert(n==0); return make_pair(start + n*(duration+gap),start+duration + n*(duration+gap));};

	/**
	 * Sets the time after which the interval becomes true again.
	 */
	inline void setGap(int g) {gap = g;};

	inline int getGap(void) const {return gap;};
	
	/** 
	 * Performs the intersection of two series of intervals
	 * given.
	 * @param other The interval to intersect with, it will be empty the first time.
	 * @param min The minimum value for the interval.
	 * @param max The maximum value for the interval.
	 */
	void merge(VIntervals & other,int  min, int max);

	/**
	 * Returns the index of the interval that corresponds
	 * to time t.
	 */
	int getIndexInterval(int t) const;

	/**
	 * Returns the tpoint associated with interval n.
	 * -1 in case it does not exist
	 */
	pair<int,int> getTPoint(int n) const;

	/**
	 * Registers a tp against the literal of the tl.
	 * @param n the index of the interval against which we are going to register.
	 * @param tp the index of the timepoint
	 */
	void addTPoint(int n, pair<int,int> tp);

	/**
	 * Deletes all the timepoints with an index greater than the given one.
	 */
	void eraseTPoint(int t);

    protected:
	int start;
	int duration;
	int gap;

	// variables for not generating again the intervals
	int nmin;
	int nmax;
	
	/**
	 * Generate intervals from min to max, based on the value of n (interval number)
	 */
	void generateNIntervals(int min,int max);

	/**
	 * Generate intervals from min to max, within a time interval. 
	 */
	void generateTIntervals(int min,int max);

	VIntervals intervals;

	/**
	 * Vector to store the timepoints registered against this literal of the tl
	 */
	vector<pair<int,pair<int,int> > > tpoints;
};

#endif
