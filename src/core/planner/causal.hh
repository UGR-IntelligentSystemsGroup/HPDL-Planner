#ifndef CAUSAL_HH
#define CAUSAL_HH

#include "core/common/constants.hh"
#include <utility>
#include <vector>
#include <stdexcept>

#define ATEND INT_MAX

using namespace std;

class LiteralEffect;
class Comparable;
class Task;
class PrimitiveTask;

typedef pair<unsigned int, unsigned int> Protection;

/**
 * This class represents the causal links between
 * two tasks.
 */
class Causal{
    public:
	Causal(LiteralEffect * ref, const Protection & p);
	Causal(LiteralEffect * ref, const Protection * p);
	Causal(const Causal & o);
	Causal(const Causal * o);

	Causal * clone(void) const {return new Causal(this);};

	/**
	 * It is a normal link.
	 */
	bool isNormalLink(void) const;
	/**
	 * It is a link with a fluent predicate.
	 */
	bool isFluentLink(void) const;
	/**
	 * It is a link with a timeline predicate.
	 */
	bool isTimeLineLink(void) const;

	inline float getTime(void) const {return time;};
	inline void setTime(float t) {time = t;};
	inline const LiteralEffect * getLiteral(void) const {return literal;};
	inline LiteralEffect * getModificableLiteral(void) const {return literal;};

	inline const PrimitiveTask * getProducer(void) const {return producer;};
	inline void setProducer(const PrimitiveTask * pt) {producer=pt;};

	inline const Task * getConsumer(void) const {return consumer;};
	inline void setConsumer(const Task * pt) {consumer=pt;};

	inline unsigned int getProtectionFirst(void) const {return protection.first;};
	inline unsigned int getProtectionSecond(void) const {return protection.second;};

	/**
	 * Prints a description of the causal link into a given
	 * stream.
	 * @param os the output stream.
	 */
	void print(ostream * os) const;

        /**
         * Checks the consistency of the link
         **/
        void checkConsistency(void) {
            if (literal == 0)  throw std::logic_error("Causal::checkConsistency (1) Null pointer");
            if (consumer == 0) throw std::logic_error("Causal::checkConsistency (3) Null pointer");
        };

    protected:
	LiteralEffect * literal;
	const PrimitiveTask * producer;
	const Task * consumer;
	// The protection interval required by the precondition
	Protection protection;
	float time;
};

typedef vector<Causal *> CLTable;
typedef CLTable::const_iterator cltcite;
typedef CLTable::iterator cltite;

#endif
