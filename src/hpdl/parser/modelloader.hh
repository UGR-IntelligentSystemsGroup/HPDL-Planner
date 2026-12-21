#ifndef HPDL_PARSER_MODELLOADER_HH
#define HPDL_PARSER_MODELLOADER_HH

#include <string>
#include <vector>

class Domain;
class Problem;
class PAPI;

/**
 * Input port: loads a domain/problem source into the session model.
 *
 * A loader adapter owns one concrete language frontend (bison HPDL, native
 * HDDL). PAPI no longer hardcodes `hddl::looksLike`: it reads the file, keeps
 * an ordered registry of loaders and lets each one, in order, claim the text.
 *
 * The source is handed over already read (the text) plus the file name for
 * diagnostics, because PAPI reports "Unable to open file" before any frontend
 * is chosen.
 */
class ModelLoader {
    public:
        virtual ~ModelLoader(void) {}

        /** Short name for diagnostics ("hpdl", "hddl"). */
        virtual const char * name(void) const = 0;

        /** True if this frontend handles the given source text. */
        virtual bool accepts(const std::string & text) const = 0;

        /** Builds a Domain from `text` and stores it in *out. */
        virtual void loadDomain(PAPI * papi, const std::string & text,
                                const std::string & origin, Domain ** out) = 0;

        /** Builds a Problem from `text` on top of the loaded domain. */
        virtual void loadProblem(PAPI * papi, const std::string & text,
                                 const std::string & origin, Problem ** out) = 0;
};

/**
 * Native HDDL frontend adapter (hpdl/parser/hddl/hddl.hh).
 * Only claims texts that really look like HDDL.
 */
class HddlLoader : public ModelLoader {
    public:
        virtual const char * name(void) const { return "hddl"; }
        virtual bool accepts(const std::string & text) const;
        virtual void loadDomain(PAPI * papi, const std::string & text,
                                const std::string & origin, Domain ** out);
        virtual void loadProblem(PAPI * papi, const std::string & text,
                                 const std::string & origin, Problem ** out);
};

/**
 * Bison/flex HPDL frontend adapter (parser/grammar/parser.yy + lexer.ll).
 * Always accepts: it is the historical `else` branch.
 */
class HpdlLoader : public ModelLoader {
    public:
        virtual const char * name(void) const { return "hpdl"; }
        virtual bool accepts(const std::string & text) const { (void) text; return true; }
        virtual void loadDomain(PAPI * papi, const std::string & text,
                                const std::string & origin, Domain ** out);
        virtual void loadProblem(PAPI * papi, const std::string & text,
                                 const std::string & origin, Problem ** out);
};

/**
 * Ordered registry of loaders tried in order (first one that accepts wins).
 * The registry owns the adapters it holds and frees them in its destructor.
 */
class ModelLoaderRegistry {
    public:
        ModelLoaderRegistry(void) : hddlEnabled(true) {}
        ~ModelLoaderRegistry(void);

        void add(ModelLoader * loader) { loaders.push_back(loader); }

        /** First enabled loader that claims `text`, or 0 if none. */
        ModelLoader * select(const std::string & text) const;

        /** setHddlInput(false): skip the HDDL adapter when selecting. */
        void setHddlEnabled(bool v) { hddlEnabled = v; }
        bool isHddlEnabled(void) const { return hddlEnabled; }

    private:
        ModelLoaderRegistry(const ModelLoaderRegistry &);
        ModelLoaderRegistry & operator=(const ModelLoaderRegistry &);

        std::vector<ModelLoader *> loaders;
        bool hddlEnabled;
};

/**
 * Default registry: HddlLoader first, HpdlLoader as the always-accepting
 * fallback. `hddlInput` mirrors PAPI::setHddlInput.
 */
class ModelLoaders {
    public:
        static ModelLoaderRegistry * create(bool hddlInput);
        static void destroy(ModelLoaderRegistry * registry);
};

#endif
