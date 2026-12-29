/*
 * CI-only synthetic IBus composition roundtrip, NOT a distributable IME.
 * Only launched on an isolated hosted fixture bus, never on a real desktop.
 * The probe owns one bounded fresh word in memory; no surrounding text,
 * external key hooks, input logs, persistent state, or automatic OS changes.
 */
#include <ibus.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ENGINE_NAME "cybtype-ci-composition-probe"
#define COMPONENT_NAME "org.freedesktop.IBus.CybTypeCiComposition"
#define WORD_MAX 40
extern int32_t cybtype_correct_utf16(const uint16_t *input, uint32_t input_len,
    uint16_t *output, uint32_t output_capacity, uint32_t mode, uint32_t *flags);

typedef struct _CybComposition {
    IBusEngine parent;
    gboolean focused, metadata, fresh;
    guint len, alphabet;
    gunichar2 word[WORD_MAX+1];
} CybComposition;
typedef struct _CybCompositionClass { IBusEngineClass parent; } CybCompositionClass;
G_DEFINE_TYPE(CybComposition, cyb_composition, IBUS_TYPE_ENGINE)

static void stage(const char *label) { puts(label); fflush(stdout); }
static void wipe(CybComposition *s) {
    // The test-only engine owns one small ephemeral buffer, never a key stream.
    memset(s->word,0,sizeof(s->word));s->len=0;s->alphabet=0;
}
static void reset_state(CybComposition *s) {
    wipe(s);s->fresh=FALSE;s->metadata=FALSE;
}
static void show_preedit(CybComposition *s) {
    GError *err=NULL;
    gchar *text=g_utf16_to_utf8(s->word,(glong)s->len,NULL,NULL,&err);
    if(!text){g_clear_error(&err);wipe(s);return;}
    ibus_engine_update_preedit_text_with_mode(IBUS_ENGINE(s),
        ibus_text_new_from_string(text),s->len,s->len!=0,IBUS_ENGINE_PREEDIT_COMMIT);
    g_free(text);
}
static void clear_preedit(CybComposition *s) {
    wipe(s);
    ibus_engine_update_preedit_text_with_mode(IBUS_ENGINE(s),
        ibus_text_new_from_string(""),0,FALSE,IBUS_ENGINE_PREEDIT_CLEAR);
}
static gboolean commit_units(CybComposition *s,const gunichar2 *units,guint len) {
    if(!s->focused||!s->metadata||!len)return FALSE;
    GError *err=NULL;gchar *text=g_utf16_to_utf8(units,len,NULL,NULL,&err);
    if(!text){g_clear_error(&err);return FALSE;}
    clear_preedit(s);
    ibus_engine_commit_text(IBUS_ENGINE(s),ibus_text_new_from_string(text));
    g_free(text);
    return TRUE;
}
static gboolean commit_literal(CybComposition *s) {
    gunichar2 input[WORD_MAX]={0};guint len=s->len;
    if(!len)return TRUE;
    memcpy(input,s->word,len*sizeof(input[0]));
    gboolean ok=commit_units(s,input,len);
    memset(input,0,sizeof(input));
    return ok;
}
static gboolean commit_word(CybComposition *s) {
    gunichar2 original[WORD_MAX+1]={0},output[80]={0};
    guint len=s->len+1;uint32_t flags=0;
    memcpy(original,s->word,s->len*sizeof(original[0]));
    original[s->len]=' ';
    int32_t n=cybtype_correct_utf16(original,len,output,80,2,&flags);
    gboolean ok=(n>0&&n<=80)?commit_units(s,output,(guint)n):
        commit_units(s,original,len); // preserve literal if Rust refuses.
    memset(original,0,sizeof(original));memset(output,0,sizeof(output));
    (void)flags;
    return ok;
}
static guint alphabet(gunichar c) {
    if((c>='a'&&c<='z')||(c>='A'&&c<='Z'))return 1;
    if((c>=0x410&&c<=0x44f)||c==0x401||c==0x451)return 2;
    return 0;
}
static void focus_in(IBusEngine *engine) {
    CybComposition *s=(CybComposition*)engine;
    reset_state(s);s->focused=TRUE;
}
static void focus_out(IBusEngine *engine) {
    CybComposition *s=(CybComposition*)engine;
    // The daemon owns the COMMIT-mode raw preedit on focus loss. Never
    // explicitly commit into a potentially changed context here.
    reset_state(s);s->focused=FALSE;
}
static void reset(IBusEngine *engine) {
    CybComposition *s=(CybComposition*)engine;
    clear_preedit(s);reset_state(s);
}
static void content_type(IBusEngine *engine,guint purpose,guint hints) {
    CybComposition *s=(CybComposition*)engine;
    // Only the already isolated synthetic client is authorized by the
    // fixture. Scope metadata alone would not authorize real desktop edits.
    gboolean ordinary=s->focused&&purpose==IBUS_INPUT_PURPOSE_FREE_FORM&&
                       hints==IBUS_INPUT_HINT_SPELLCHECK;
    if(s->metadata!=ordinary){
        if(!ordinary && s->len)clear_preedit(s);
        s->fresh=FALSE;wipe(s);
    }
    s->metadata=ordinary;
}
static gboolean process_key(IBusEngine *engine,guint keyval,guint keycode,guint state) {
    (void)keycode;
    CybComposition *s=(CybComposition*)engine;
    if(!s->focused||!s->metadata)return FALSE;
    if(state&IBUS_RELEASE_MASK)return FALSE;
    // Modifier-bearing events (except Shift) are host-owned. Never consume.
    if(state&~IBUS_SHIFT_MASK){
        if(s->len&&!commit_literal(s))return FALSE;
        s->fresh=FALSE;return FALSE;
    }
    if(keyval==IBUS_KEY_space && state==0){
        if(s->len){gboolean ok=commit_word(s);s->fresh=ok;return ok;}
        s->fresh=TRUE;return FALSE; // literal host-owned boundary
    }
    if(keyval==IBUS_KEY_Return || keyval==IBUS_KEY_KP_Enter){
        if(s->len&&!commit_literal(s))return FALSE;
        s->fresh=TRUE;return FALSE;
    }
    if(keyval==IBUS_KEY_BackSpace){
        if(s->len){s->word[--s->len]=0;if(!s->len)s->alphabet=0;show_preedit(s);return TRUE;}
        s->fresh=FALSE;return FALSE;
    }
    gunichar c=ibus_keyval_to_unicode(keyval);guint script=alphabet(c);
    if(!script||!s->fresh||s->len>=WORD_MAX||(s->len&&s->alphabet!=script)){
        // No guessed suffix: commit the raw owned prefix before allowing
        // the host-owned current key, then stay literal until a boundary.
        if(s->len&&!commit_literal(s))return FALSE;
        s->fresh=FALSE;return FALSE;
    }
    s->alphabet=script;
    s->word[s->len++]=(gunichar2)c;
    show_preedit(s);return TRUE;
}
static void cyb_composition_init(CybComposition *self) { reset_state(self);self->focused=FALSE; }
static void cyb_composition_class_init(CybCompositionClass *klass) {
    IBusEngineClass *engine=IBUS_ENGINE_CLASS(klass);
    engine->focus_in=focus_in;engine->focus_out=focus_out;
    engine->reset=reset;engine->disable=focus_out;
    engine->set_content_type=content_type;engine->process_key_event=process_key;
}

static gboolean isolated_ci(void) {
    const char *actions=g_getenv("GITHUB_ACTIONS"),*hosted=g_getenv("RUNNER_ENVIRONMENT");
    const char *address=g_getenv("IBUS_ADDRESS"),*fixture=g_getenv("CYBTYPE_IBUS_TEST_DIR");
    if(!actions||strcmp(actions,"true")||!hosted||strcmp(hosted,"github-hosted")||
       !fixture||fixture[0]!='/'||!address)return FALSE;
    gchar *expected=g_strdup_printf("unix:path=%s/ibus.sock",fixture);
    gboolean same=!strcmp(address,expected);g_free(expected);return same;
}
static int engine_main(void) {
    IBusBus *bus=ibus_bus_new();
    if(!ibus_bus_is_connected(bus)){g_object_unref(bus);return 2;}
    IBusFactory *factory=ibus_factory_new(ibus_bus_get_connection(bus));
    ibus_factory_add_engine(factory,ENGINE_NAME,cyb_composition_get_type());
    IBusComponent *component=ibus_component_new(COMPONENT_NAME,
        "Synthetic CI composition probe","0.1","MIT","CybSpark",
        "https://github.com/CybSpark/CybType","","");
    g_object_ref_sink(component);
    ibus_component_add_engine(component,ibus_engine_desc_new(ENGINE_NAME,
        "CybType CI composition","Private CI fixture only","en",
        "MIT","CybSpark","","us"));
    if(!ibus_bus_register_component(bus,component)){
        g_object_unref(component);g_object_unref(factory);g_object_unref(bus);return 3;
    }
    stage("ENGINE_READY");
    ibus_main();
    g_object_unref(component);g_object_unref(factory);g_object_unref(bus);
    return 0;
}

// Only the private synthetic client keeps known fixture output for comparison.
// Nothing is printed beyond fixed result categories, and no real editor exists.
typedef struct {
    gchar *preedit;GString *commits;guint commit_count;gboolean unexpected;
} ClientState;
static void capture_commit(IBusInputContext *ctx,IBusText *text,gpointer data) {
    (void)ctx;ClientState *s=data;
    const gchar *v=ibus_text_get_text(text);
    if(!v||strlen(v)>512||s->commits->len+strlen(v)>1024){s->unexpected=TRUE;return;}
    g_string_append(s->commits,v);++s->commit_count;
}
static void capture_preedit(IBusInputContext *ctx,IBusText *text,guint cursor,gboolean visible,gpointer data) {
    (void)ctx;(void)cursor;ClientState *s=data;
    const gchar *v=ibus_text_get_text(text);
    if(!v||strlen(v)>256){s->unexpected=TRUE;return;}
    g_free(s->preedit);s->preedit=g_strdup(visible?v:"");
}
static void unexpected_forward(IBusInputContext *ctx,guint keyval,guint keycode,guint state,gpointer data) {
    (void)ctx;(void)keyval;(void)keycode;(void)state;((ClientState*)data)->unexpected=TRUE;
}
static void unexpected_delete(IBusInputContext *ctx,gint offset,guint count,gpointer data) {
    (void)ctx;(void)offset;(void)count;((ClientState*)data)->unexpected=TRUE;
}
static void pump(unsigned n) {
    for(unsigned i=0;i<n;++i){
        while(g_main_context_iteration(NULL,FALSE)){}
        g_usleep(10000);
    }
}
static void clear_client(ClientState *s) {
    g_string_truncate(s->commits,0);s->commit_count=0;g_free(s->preedit);s->preedit=g_strdup("");
}
static IBusInputContext *new_context(IBusBus *bus,ClientState *s) {
    IBusInputContext *ctx=ibus_bus_create_input_context(bus,"CybTypeCiSynthetic");
    if(!ctx)return NULL;
    ibus_input_context_set_capabilities(ctx,IBUS_CAP_FOCUS|IBUS_CAP_PREEDIT_TEXT);
    g_signal_connect(ctx,"commit-text",G_CALLBACK(capture_commit),s);
    g_signal_connect(ctx,"update-preedit-text",G_CALLBACK(capture_preedit),s);
    g_signal_connect(ctx,"forward-key-event",G_CALLBACK(unexpected_forward),s);
    g_signal_connect(ctx,"delete-surrounding-text",G_CALLBACK(unexpected_delete),s);
    return ctx;
}
static gboolean focus(IBusInputContext *ctx) {
    ibus_input_context_focus_in(ctx);ibus_input_context_set_engine(ctx,ENGINE_NAME);
    for(unsigned i=0;i<200;++i){
        IBusEngineDesc *desc=ibus_input_context_get_engine(ctx);
        if(desc&&g_strcmp0(ibus_engine_desc_get_name(desc),ENGINE_NAME)==0)return TRUE;
        pump(1);
    }
    return FALSE;
}
static void scope(IBusInputContext *ctx,guint purpose,guint hints) {
    ibus_input_context_set_content_type(ctx,purpose,hints);pump(20);
}
static gboolean key(IBusInputContext *ctx,guint keyval,gboolean expect_handled) {
    gboolean handled=ibus_input_context_process_key_event(ctx,keyval,0,0);
    pump(10);return handled==expect_handled;
}
static gboolean letters(IBusInputContext *ctx,const gchar *word,gboolean expect_handled) {
    for(const gchar *p=word;*p;p=g_utf8_next_char(p)){
        if(!key(ctx,ibus_unicode_to_keyval(g_utf8_get_char(p)),expect_handled))return FALSE;
    }
    return TRUE;
}
static gboolean exact(ClientState *s,const gchar *commit,const gchar *preedit,guint count) {
    return !s->unexpected&&s->commit_count==count&&
        !g_strcmp0(s->commits->str,commit)&&!g_strcmp0(s->preedit,preedit);
}
static int client_main(void) {
    int rc=4;IBusBus *bus=ibus_bus_new();IBusInputContext *a=NULL,*b=NULL,*c=NULL,*d=NULL;
    ClientState one={g_strdup(""),g_string_new(""),0,FALSE};
    ClientState two={g_strdup(""),g_string_new(""),0,FALSE};
    ClientState three={g_strdup(""),g_string_new(""),0,FALSE};
    ClientState four={g_strdup(""),g_string_new(""),0,FALSE};
    if(!ibus_bus_is_connected(bus)||!ibus_bus_set_global_engine(bus,ENGINE_NAME))goto done;
    a=new_context(bus,&one);b=new_context(bus,&two);c=new_context(bus,&three);d=new_context(bus,&four);
    if(!a||!b||!c||!d||!focus(a))goto done;
    scope(a,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_SPELLCHECK);
    clear_client(&one);
    // Initial caret is not proven empty: no correction before a host-owned space.
    rc=5;
    if(!letters(a,"ghbdtn",FALSE)||!key(a,IBUS_KEY_space,FALSE)||!exact(&one,"","",0))goto done;
    stage("INITIAL_UNKNOWN_PASSTHROUGH");
    rc=6;
    if(!letters(a,"ghbdtn",TRUE)||!exact(&one,"","ghbdtn",0)||
       !key(a,IBUS_KEY_space,TRUE)||!exact(&one,"привет ","",1))goto done;
    stage("FRESH_EN_RU_EXACT_COMMIT");
    rc=7;clear_client(&one);
    if(!letters(a,"руддщ",TRUE)||!key(a,IBUS_KEY_space,TRUE)||!exact(&one,"hello ","",1))goto done;
    stage("FRESH_RU_EN_EXACT_COMMIT");
    rc=8;clear_client(&one);
    if(!letters(a,"ghbdtn",TRUE)||!key(a,IBUS_KEY_slash,FALSE)||
       !exact(&one,"ghbdtn","",1)||!letters(a,"docment",FALSE)||
       !key(a,IBUS_KEY_space,FALSE)||!exact(&one,"ghbdtn","",1))goto done;
    stage("RAW_PREFIX_AND_PATH_SUFFIX_PRESERVED");
    rc=9;clear_client(&one);
    if(!letters(a,"ghbdtn",TRUE)||!exact(&one,"","ghbdtn",0))goto done;
    ibus_input_context_focus_out(a);pump(30);
    if(!focus(b))goto done;
    scope(b,IBUS_INPUT_PURPOSE_PASSWORD,IBUS_INPUT_HINT_PRIVATE);clear_client(&two);
    if(!letters(b,"ghbdtn",FALSE)||!key(b,IBUS_KEY_space,FALSE)||!exact(&two,"","",0))goto done;
    // Exact original raw preedit should have been committed only to old A
    // by the daemon's COMMIT-on-focus-loss lifecycle, never to new B.
    if(!exact(&one,"ghbdtn","",1))goto done;
    stage("FOCUS_TRANSFER_RAW_OLD_CONTEXT_ONLY");
    stage("PASSWORD_PRIVATE_PASSTHROUGH");
    rc=10;
    ibus_input_context_focus_out(b);pump(20);
    if(!focus(c))goto done;
    scope(c,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_NO_SPELLCHECK);clear_client(&three);
    if(!letters(c,"ghbdtn",FALSE)||!key(c,IBUS_KEY_space,FALSE)||!exact(&three,"","",0))goto done;
    stage("UNVERIFIED_PASSTHROUGH");
    rc=11;
    ibus_input_context_focus_out(c);pump(20);
    if(!focus(a))goto done;
    // Force metadata change, then require a fresh boundary on re-entry.
    scope(a,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_NO_SPELLCHECK);
    scope(a,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_SPELLCHECK);clear_client(&one);
    if(!letters(a,"ghbdtn",FALSE)||!key(a,IBUS_KEY_space,FALSE)||
       !letters(a,"ghbdtn",TRUE)||!key(a,IBUS_KEY_BackSpace,TRUE)||
       !exact(&one,"","ghbdt",0)||!letters(a,"n",TRUE)||
       !key(a,IBUS_KEY_space,TRUE)||!exact(&one,"привет ","",1))goto done;
    stage("FOCUS_REARM_AND_PREEDIT_BACKSPACE");
    rc=12;clear_client(&one);
    if(!letters(a,"ghbdtn",TRUE)||!exact(&one,"","ghbdtn",0))goto done;
    // A purpose change in the same context does NOT prove that its former
    // raw preedit is still authorized. Clear it, never commit it into a
    // newly private field. This exposes a raw-preedit loss edge case that
    // must be addressed before any distributable production input service.
    scope(a,IBUS_INPUT_PURPOSE_PASSWORD,IBUS_INPUT_HINT_PRIVATE);
    if(!exact(&one,"","",0)||!letters(a,"ghbdtn",FALSE)||
       !key(a,IBUS_KEY_space,FALSE)||!exact(&one,"","",0))goto done;
    stage("DYNAMIC_PROTECTED_SCOPE_NO_COMMIT_PREEDIT_CANCELLED");
    rc=13;
    scope(a,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_SPELLCHECK);
    if(!letters(a,"ghbdtn",FALSE)||!key(a,IBUS_KEY_space,FALSE)||
       !letters(a,"ghbdtn",TRUE)||!key(a,IBUS_KEY_space,TRUE)||
       !exact(&one,"привет ","",1))goto done;
    stage("DYNAMIC_SCOPE_FRESH_BOUNDARY_REARM");
    rc=14;clear_client(&one);
    if(!letters(a,"g",TRUE)||!letters(a,"р",FALSE)||
       !letters(a,"ghbdtn",FALSE)||!key(a,IBUS_KEY_space,FALSE)||
       !exact(&one,"g","",1))goto done;
    stage("MIXED_SCRIPT_RAW_PREFIX_NO_SUFFIX_REPAIR");
    rc=15;clear_client(&one);
    const gchar *longword="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    if(!letters(a,longword,TRUE)||!exact(&one,"",longword,0)||
       !letters(a,"a",FALSE)||!letters(a,"ghbdtn",FALSE)||
       !key(a,IBUS_KEY_space,FALSE)||!exact(&one,longword,"",1))goto done;
    stage("WORD_LIMIT_RAW_PREFIX_AND_LITERAL_SUFFIX");
    rc=16;
    ibus_input_context_focus_out(a);pump(20);
    // New input context without set_content_type: do not inherit ordinary
    // metadata from a previous client, even after a literal space.
    if(!focus(d))goto done;
    clear_client(&four);
    if(!letters(d,"ghbdtn",FALSE)||!key(d,IBUS_KEY_space,FALSE)||
       !letters(d,"ghbdtn",FALSE)||!key(d,IBUS_KEY_space,FALSE)||
       !exact(&four,"","",0))goto done;
    stage("NEW_UNMARKED_CONTEXT_NO_STALE_AUTHORIZATION");
    if(ibus_input_context_needs_surrounding_text(d))goto done;
    stage("CLIENT_NO_SURROUNDING_TEXT_REQUEST");
    rc=0;
done:
    if(d){ibus_input_context_focus_out(d);g_object_unref(d);}
    if(a){ibus_input_context_focus_out(a);g_object_unref(a);}
    if(b)g_object_unref(b);
    if(c)g_object_unref(c);
    g_object_unref(bus);
    g_free(one.preedit);g_free(two.preedit);g_free(three.preedit);g_free(four.preedit);
    g_string_free(one.commits,TRUE);g_string_free(two.commits,TRUE);g_string_free(three.commits,TRUE);g_string_free(four.commits,TRUE);
    if(rc)fprintf(stderr,"SYNTHETIC_CLIENT_FAILED_STAGE_%d\n",rc);
    return rc;
}
int main(int argc,char **argv) {
    if(!isolated_ci()||argc!=2)return 1;
    ibus_init();
    if(!strcmp(argv[1],"engine"))return engine_main();
    if(!strcmp(argv[1],"client"))return client_main();
    return 1;
}
