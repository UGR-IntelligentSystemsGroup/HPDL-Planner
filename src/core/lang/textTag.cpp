#include "core/lang/textTag.hh"

// function that processes the metatags of interpreted text
string processTextTag(Engine * engine, const string & input, const ParameterContainer * pc) {
    string output;
    vector<pair<pair<int,int>, string> > counters;
    keylistcit bk, ek;
    char modificador = 'n';
    bool detected_modificador = false;

    // Initialize the counters structure
    if(pc){
	ek = pc->parametersEnd();
	for(bk = pc->parametersBegin(); bk!=ek; bk++){
	    output = engine->getTermTable()->getTerm(*bk)->getName();
	    output = output.substr(1,output.size());
	    counters.push_back(make_pair(make_pair(0,output.size()),output));
	}
    }
    counters.push_back(make_pair(make_pair(0,5),"start"));
    counters.push_back(make_pair(make_pair(0,3),"end"));
    counters.push_back(make_pair(make_pair(0,8),"duration"));

    ostringstream os;
    string::const_iterator b, e = input.end(),mark;
    vector<pair<pair<int,int>,string> >::iterator cb, ce = counters.end();
    bool searching;
    int longest;
    bool inVar = false;


    for(b=input.begin();b!=e;b++){
	// As long as we do not find a question mark, the input is copied directly
	// to the output
	if(!inVar){
	    detected_modificador = false;
	    if(*b == '?'){
		mark = b;
		// We are in a variable, a substitution is possible
		inVar = true;
		// Detecting modifiers
		if((b+1) != e && (b+2) != e && *(b+1) == '%'){
		    modificador = *(b+2);
		    b = b+2;
		    detected_modificador = true;
		}
	    }
	    else {
		os << *b;
	    }
	}
	else{
	    // We walk all the strings at once looking for the strings we can
	    // substitute.
	    searching = false;
	    for(cb = counters.begin();cb!=ce;cb++){
		if((*cb).first.first != -1){
		    if((*cb).first.first < (*cb).first.second){
			if(toupper((*cb).second[(*cb).first.first]) == toupper(*b)){
			    // So far the string keeps matching
			    (*cb).first.first++;
			    searching = true;
			}
			else{
			    // We mark the string as invalid
			    (*cb).first.first = -1;
			}
		    }
		}
	    }

	    if(!searching){
		// None of the strings matches or a string was already substituted
		inVar = false;

		// We walk the vector again, resetting the counters
		// and looking for the longest string that was found completely
		longest = -1;

		for(cb = counters.begin();cb!=ce;cb++){
		    if((*cb).first.first == (*cb).first.second){
			if (longest == -1)
			    longest = distance(counters.begin(),cb);
			else if(counters[longest].first.first < (*cb).first.first)
			    // There was already a substitution but the new substitution is longer
			    // than the previous one.
			    longest = distance(counters.begin(),cb);
		    }
		    (*cb).first.first = 0;
		}

		if(longest != -1){
		    // We have found a substitution
		    // we substitute and place the pointer so that
		    // it continues after the substitution
		    if(detected_modificador){
			os << "$" << modificador << (longest +1);
			b = mark + (counters[longest].first.second + 2);
		    }
		    else{
			os << "$" << (longest +1);
			b = mark + (counters[longest].first.second);
		    }
		}
		else {
		    // There are no substitutions, we write everything we left
		    // behind
		    os << input.substr(distance(input.begin(),mark),distance(mark,b)+1);
		}
	    }
	}
    }


    if(inVar){
	// The string ended while we were looking for a substitution, it is necessary to write
	// what is left at the end.
	longest = -1;

	for(cb = counters.begin();cb!=ce;cb++){
	    if((*cb).first.first == (*cb).first.second){
		if (longest == -1)
		    longest = distance(counters.begin(),cb);
		else if(counters[longest].first.first < (*cb).first.first)
		    longest = distance(counters.begin(),cb);
	    }
	    (*cb).first.first = 0;
	}

	if(longest != -1){
	    if(detected_modificador){
		os << "$" << modificador << (longest +1);
		b = mark + (counters[longest].first.second+2);
	    }
	    else{
		os << "$" << (longest +1);
		b = mark + (counters[longest].first.second);
	    }
	    b++;
	    if(b!=e)
		// even so something may be left at the end
		os << input.substr(distance(input.begin(),b),distance(input.begin(),e));
	}
	else {
	    os << input.substr(distance(input.begin(),mark),distance(input.begin(),b));
	}
    }

    output = os.str();
    return output;
};

TextTag::TextTag(const char * n)
    :Tag(n){
};

