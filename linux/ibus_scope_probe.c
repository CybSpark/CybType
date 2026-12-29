/*
 * Disposable CI-only IBus metadata probe. This is not a shipped IME.
 * The engine never reads key values, surrounding text, or app metadata;
 * it never consumes, forwards, commits, or changes any input.
 */
#include <ibus.h>
#include <stdio.h>
#include <string.h>

#define PROBE_NAME "cybtype-ci-readonly-probe"
#define COMPONENT_NAME "org.freedesktop.IBus.CybTypeCiProbe"

typedef struct _CybProbe { IBusEngine parent; } CybProbe;
typedef struct _CybProbeClass { IBusEngineClass parent; } CybProbeClass;
G_DEFINE_TYPE(CybProbe, cyb_probe, IBUS_TYPE_ENGINE)

static void stage(const char *label) {
    puts(label);
    fflush(stdout);
}
static void on_focus_in(IBusEngine *engine) {
    (void) engine;
    stage("FOCUS_IN");
}
static void on_focus_out(IBusEngine *engine) {
    (void) engine;
    stage("FOCUS_OUT");
}
static void on_reset(IBusEngine *engine) {
    (void) engine;
    stage("RESET");
}
static void on_content_type(IBusEngine *engine, guint purpose, guint hints) {
    (void) engine;
    if ((hints & IBUS_INPUT_HINT_PRIVATE) ||
        purpose == IBUS_INPUT_PURPOSE_PASSWORD || purpose == IBUS_INPUT_PURPOSE_PIN ||
        purpose == IBUS_INPUT_PURPOSE_EMAIL || purpose == IBUS_INPUT_PURPOSE_URL ||
        purpose == IBUS_INPUT_PURPOSE_NAME || purpose == IBUS_INPUT_PURPOSE_PHONE ||
        purpose == IBUS_INPUT_PURPOSE_DIGITS || purpose == IBUS_INPUT_PURPOSE_NUMBER ||
        purpose == IBUS_INPUT_PURPOSE_TERMINAL) {
        stage("SCOPE_PROTECTED");
    } else if (purpose == IBUS_INPUT_PURPOSE_FREE_FORM &&
               hints == IBUS_INPUT_HINT_SPELLCHECK) {
        // The metadata callback alone is NOT permission to edit or proof of a
        // real ordinary field. This label is purely an observable test stage.
        stage("SCOPE_ORDINARY_METADATA_ONLY");
    } else {
        stage("SCOPE_UNVERIFIED");
    }
}
static gboolean on_process(IBusEngine *engine, guint keyval, guint keycode, guint state) {
    // All values are deliberately ignored, including modifiers.
    (void) engine; (void) keyval; (void) keycode; (void) state;
    stage("PASS_THROUGH");
    return FALSE;
}
static void cyb_probe_init(CybProbe *self) { (void) self; }
static void cyb_probe_class_init(CybProbeClass *klass) {
    IBusEngineClass *engine = IBUS_ENGINE_CLASS(klass);
    engine->focus_in = on_focus_in;
    engine->focus_out = on_focus_out;
    engine->reset = on_reset;
    engine->set_content_type = on_content_type;
    engine->process_key_event = on_process;
}

static gboolean isolated_ci(void) {
    const char *actions = g_getenv("GITHUB_ACTIONS");
    const char *hosted = g_getenv("RUNNER_ENVIRONMENT");
    const char *address = g_getenv("IBUS_ADDRESS");
    const char *fixture = g_getenv("CYBTYPE_IBUS_TEST_DIR");
    // Match the exact private bus endpoint set by the fixture shell.
    if (!actions || strcmp(actions,"true") || !hosted || strcmp(hosted,"github-hosted") ||
        !fixture || fixture[0] != '/' || !address)
        return FALSE;
    gchar *expected = g_strdup_printf("unix:path=%s/ibus.sock",fixture);
    gboolean same = !strcmp(address,expected);
    g_free(expected);
    return same;
}
static int engine_main(void) {
    IBusBus *bus = ibus_bus_new();
    if (!ibus_bus_is_connected(bus)) {
        g_object_unref(bus);
        return 2;
    }
    IBusFactory *factory = ibus_factory_new(ibus_bus_get_connection(bus));
    ibus_factory_add_engine(factory,PROBE_NAME,cyb_probe_get_type());
    IBusComponent *component = ibus_component_new(
        COMPONENT_NAME,"CybType CI-only scope probe","0.1","MIT","CybSpark",
        "https://github.com/CybSpark/CybType","","");
    IBusEngineDesc *desc = ibus_engine_desc_new(
        PROBE_NAME,"CybType read-only CI probe","Synthetic scope test only",
        "en","MIT","CybSpark","","us");
    ibus_component_add_engine(component,desc);
    g_object_ref_sink(component);
    gboolean registered = ibus_bus_register_component(bus,component);
    if (!registered) {
        g_object_unref(component);g_object_unref(factory);g_object_unref(bus);
        return 3;
    }
    stage("ENGINE_READY");
    ibus_main();
    g_object_unref(component);g_object_unref(factory);g_object_unref(bus);
    return 0;
}

static gboolean output_seen = FALSE, key_probe_active = FALSE;
static void unexpected_commit(IBusInputContext *context, IBusText *text, gpointer data) {
    (void) context; (void) text; (void) data;
    output_seen = TRUE;
}
static void unexpected_preedit(IBusInputContext *context, IBusText *text,
                               guint cursor, gboolean visible, gpointer data) {
    (void) context; (void) text; (void) cursor; (void) data;
    // Invisible cleanup outside a key probe is a lifecycle notification.
    if (key_probe_active || visible) output_seen = TRUE;
}
static void unexpected_forward(IBusInputContext *context,guint keyval,guint keycode,guint modifiers,gpointer data) {
    (void) context;(void) keyval;(void) keycode;(void) modifiers;(void) data;
    output_seen=TRUE;
}
static void unexpected_delete(IBusInputContext *context,gint offset,guint count,gpointer data) {
    (void) context;(void) offset;(void) count;(void) data;
    output_seen=TRUE;
}
static void pump(void) {
    while (g_main_context_iteration(NULL,FALSE)) {}
    g_usleep(10000);
}
static gboolean probe_scope(IBusInputContext *ctx,guint purpose,guint hints) {
    ibus_input_context_set_content_type(ctx,purpose,hints);
    for (unsigned i=0;i<20;++i) pump();
    // Only one synthetic fixture key on the private bus. The engine is
    // required to return FALSE; the native app would handle it normally.
    key_probe_active=TRUE;
    gboolean handled=ibus_input_context_process_key_event(ctx,IBUS_KEY_a,0,0);
    for (unsigned i=0;i<10;++i) pump();
    key_probe_active=FALSE;
    return !handled && !output_seen && !ibus_input_context_needs_surrounding_text(ctx);
}
static int client_main(void) {
    IBusBus *bus = ibus_bus_new();
    if (!ibus_bus_is_connected(bus)){g_object_unref(bus);return 4;}
    // This is the disposable private daemon, not a desktop configuration.
    if (!ibus_bus_set_global_engine(bus,PROBE_NAME)) {
        g_object_unref(bus);return 5;
    }
    IBusInputContext *ctx = ibus_bus_create_input_context(bus,"CybTypeCiSynthetic");
    if (!ctx){g_object_unref(bus);return 6;}
    ibus_input_context_set_capabilities(ctx,IBUS_CAP_FOCUS|IBUS_CAP_PREEDIT_TEXT);
    g_signal_connect(ctx,"commit-text",G_CALLBACK(unexpected_commit),NULL);
    g_signal_connect(ctx,"update-preedit-text",G_CALLBACK(unexpected_preedit),NULL);
    g_signal_connect(ctx,"forward-key-event",G_CALLBACK(unexpected_forward),NULL);
    g_signal_connect(ctx,"delete-surrounding-text",G_CALLBACK(unexpected_delete),NULL);
    ibus_input_context_focus_in(ctx);
    ibus_input_context_set_engine(ctx,PROBE_NAME);
    gboolean active=FALSE;
    for(unsigned i=0;i<200;++i){
        IBusEngineDesc *desc=ibus_input_context_get_engine(ctx);
        if(desc && g_strcmp0(ibus_engine_desc_get_name(desc),PROBE_NAME)==0)active=TRUE;
        // get_engine returns a borrowed description; no unref.
        if(active)break;
        pump();
    }
    if(!active){ibus_input_context_focus_out(ctx);g_object_unref(ctx);g_object_unref(bus);return 7;}
    stage("CLIENT_ENGINE_CONFIRMED");
    gboolean ok=probe_scope(ctx,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_SPELLCHECK) &&
        probe_scope(ctx,IBUS_INPUT_PURPOSE_PASSWORD,IBUS_INPUT_HINT_PRIVATE) &&
        probe_scope(ctx,IBUS_INPUT_PURPOSE_PIN,IBUS_INPUT_HINT_PRIVATE) &&
        probe_scope(ctx,IBUS_INPUT_PURPOSE_URL,IBUS_INPUT_HINT_NONE) &&
        probe_scope(ctx,IBUS_INPUT_PURPOSE_TERMINAL,IBUS_INPUT_HINT_NONE) &&
        probe_scope(ctx,IBUS_INPUT_PURPOSE_FREE_FORM,IBUS_INPUT_HINT_NO_SPELLCHECK);
    ibus_input_context_reset(ctx);
    ibus_input_context_focus_out(ctx);
    for(unsigned i=0;i<20;++i) pump();
    g_object_unref(ctx);g_object_unref(bus);
    if(!ok||output_seen)return 8;
    stage("CLIENT_PASS_THROUGH_NO_PREEDIT_OR_COMMIT");
    return 0;
}
int main(int argc,char **argv) {
    if(!isolated_ci()||argc!=2)return 1;
    ibus_init();
    if(!strcmp(argv[1],"engine"))return engine_main();
    if(!strcmp(argv[1],"client"))return client_main();
    return 1;
}
