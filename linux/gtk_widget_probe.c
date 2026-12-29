/*
 * Real GTK3 widget acceptance in the CI-only private Xvfb/IBus session.
 * XTEST events are sent only to our exact focused synthetic widget/window,
 * never an existing desktop or user process. No real text or log captured.
 */
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <ibus.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <stdio.h>
#include <string.h>

#define ENGINE_NAME "cybtype-ci-composition-probe"
static void stage(const char *label){puts(label);fflush(stdout);}
static gboolean isolated_ci(void) {
    const char *actions=g_getenv("GITHUB_ACTIONS"),*hosted=g_getenv("RUNNER_ENVIRONMENT");
    const char *address=g_getenv("IBUS_ADDRESS"),*fixture=g_getenv("CYBTYPE_IBUS_TEST_DIR");
    const char *backend=g_getenv("GDK_BACKEND"),*im=g_getenv("GTK_IM_MODULE");
    if(!actions||strcmp(actions,"true")||!hosted||strcmp(hosted,"github-hosted")||
       !fixture||fixture[0]!='/'||!address||!backend||strcmp(backend,"x11")||!im||strcmp(im,"ibus"))return FALSE;
    gchar *expected=g_strdup_printf("unix:path=%s/ibus.sock",fixture);
    gboolean same=!strcmp(address,expected);g_free(expected);return same;
}
static void pump(unsigned count){
    for(unsigned i=0;i<count;++i){
        while(g_main_context_iteration(NULL,FALSE)){}
        g_usleep(10000);
    }
}
typedef struct{
    GtkWidget *window,*ordinary,*password,*unverified;
    Display *display;
    Window xid;
} Fixture;
static GtkWidget *entry(GtkBox *box,const char *label,GtkInputPurpose purpose,GtkInputHints hints,gboolean visible){
    gtk_box_pack_start(box,gtk_label_new(label),FALSE,FALSE,0);
    GtkWidget *widget=gtk_entry_new();
    gtk_entry_set_input_purpose(GTK_ENTRY(widget),purpose);
    gtk_entry_set_input_hints(GTK_ENTRY(widget),hints);
    gtk_entry_set_visibility(GTK_ENTRY(widget),visible);
    // Explicit toolkit input module selection within this test client only.
    g_object_set(widget,"im-module","ibus",NULL);
    gtk_box_pack_start(box,widget,FALSE,FALSE,0);
    return widget;
}
static gboolean own_focus(Fixture *f,GtkWidget *widget){
    if(!gtk_widget_get_mapped(f->window)||gtk_window_get_focus(GTK_WINDOW(f->window))!=widget)return FALSE;
    Window focus=None;int revert=0;
    XGetInputFocus(f->display,&focus,&revert);
    return focus==f->xid;
}
static gboolean focus_widget(Fixture *f,GtkWidget *widget,gboolean clear){
    if(clear)gtk_entry_set_text(GTK_ENTRY(widget),"");
    gtk_widget_grab_focus(widget);gtk_editable_set_position(GTK_EDITABLE(widget),-1);
    // No window manager in Xvfb: explicitly focus our own mapped window.
    XSetInputFocus(f->display,f->xid,RevertToParent,CurrentTime);XSync(f->display,False);
    pump(45);
    return own_focus(f,widget);
}
static gboolean key(Fixture *f,GtkWidget *widget,KeySym sym){
    if(!own_focus(f,widget))return FALSE;
    KeyCode code=XKeysymToKeycode(f->display,sym);if(!code)return FALSE;
    if(!XTestFakeKeyEvent(f->display,code,True,CurrentTime))return FALSE;
    if(!XTestFakeKeyEvent(f->display,code,False,CurrentTime))return FALSE;
    XSync(f->display,False);pump(12);
    return own_focus(f,widget);
}
static gboolean type(Fixture *f,GtkWidget *widget,const char *text){
    for(const char *p=text;*p;++p){
        KeySym sym=*p==' '?XK_space:(*p>='a'&&*p<='z'?(KeySym)(XK_a+(*p-'a')):NoSymbol);
        if(sym==NoSymbol||!key(f,widget,sym))return FALSE;
    }
    return TRUE;
}
static gboolean exact(GtkWidget *widget,const char *expected){
    return !strcmp(gtk_entry_get_text(GTK_ENTRY(widget)),expected);
}
int main(int argc,char **argv){
    if(!isolated_ci())return 1;
    ibus_init();
    IBusBus *bus=ibus_bus_new();
    if(!ibus_bus_is_connected(bus)||!ibus_bus_set_global_engine(bus,ENGINE_NAME)){
        g_object_unref(bus);return 2;
    }
    if(!gtk_init_check(&argc,&argv)){g_object_unref(bus);return 3;}
    GdkDisplay *display=gdk_display_get_default();
    if(!display||!GDK_IS_X11_DISPLAY(display)){g_object_unref(bus);return 4;}
    Fixture f={0};f.display=gdk_x11_display_get_xdisplay(display);
    int event=0,error=0,major=0,minor=0;
    if(!XTestQueryExtension(f.display,&event,&error,&major,&minor)){g_object_unref(bus);return 5;}
    f.window=gtk_window_new(GTK_WINDOW_TOPLEVEL);gtk_window_set_title(GTK_WINDOW(f.window),"CybType CI synthetic GTK widgets");
    gtk_window_set_default_size(GTK_WINDOW(f.window),540,240);
    GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,8);
    gtk_container_set_border_width(GTK_CONTAINER(box),16);
    gtk_container_add(GTK_CONTAINER(f.window),box);
    f.ordinary=entry(GTK_BOX(box),"Ordinary synthetic entry",GTK_INPUT_PURPOSE_FREE_FORM,GTK_INPUT_HINT_SPELLCHECK,TRUE);
    f.password=entry(GTK_BOX(box),"Dummy password entry",GTK_INPUT_PURPOSE_PASSWORD,GTK_INPUT_HINT_NO_SPELLCHECK,FALSE);
    f.unverified=entry(GTK_BOX(box),"No-spellcheck entry",GTK_INPUT_PURPOSE_FREE_FORM,GTK_INPUT_HINT_NO_SPELLCHECK,TRUE);
    gtk_widget_show_all(f.window);pump(40);
    GdkWindow *gwin=gtk_widget_get_window(f.window);
    if(!gwin||!GDK_IS_X11_WINDOW(gwin)){gtk_widget_destroy(f.window);g_object_unref(bus);return 6;}
    f.xid=gdk_x11_window_get_xid(gwin);
    int rc=7;gboolean corrected=FALSE;
    if(!f.xid||!focus_widget(&f,f.ordinary,TRUE))goto done;
    // Initial caret is unknown. A literal first word and space arm a fresh
    // service-owned ordinary word, if GTK really supplies the tested metadata.
    if(!type(&f,f.ordinary,"hello ")||!exact(f.ordinary,"hello "))goto done;
    rc=8;
    if(!type(&f,f.ordinary,"ghbdtn "))goto done;
    if(exact(f.ordinary,"hello привет ")){
        corrected=TRUE;stage("GTK_ORDINARY_EXACT_RUST_CORRECTION");
    }else if(exact(f.ordinary,"hello ghbdtn ")){
        stage("GTK_ORDINARY_LITERAL_NOT_A_CORRECTION_PASS");
    }else goto done;
    // Exercise focus transfer while the initial ordinary metadata is still
    // current, rather than assuming a toolkit replays it on later re-focus.
    rc=9;
    const char *committed=corrected?"hello привет ":"hello ghbdtn ";
    const char *raw=corrected?"hello привет ghbdtn":"hello ghbdtn ghbdtn";
    if(!type(&f,f.ordinary,"ghbdtn"))goto done;
    gboolean pending=corrected&&exact(f.ordinary,committed);
    if(pending)stage("GTK_OWNED_PREEDIT_PENDING");
    else if(exact(f.ordinary,raw))stage("GTK_FOCUS_TEST_LITERAL_NO_PREEDIT");
    else goto done;
    rc=10;
    if(!focus_widget(&f,f.password,TRUE)||!exact(f.password,""))goto done;
    if(exact(f.ordinary,raw))stage(pending?"GTK_FOCUS_RAW_OLD_WIDGET_ONLY":"GTK_FOCUS_LITERAL_OLD_WIDGET_ONLY");
    else if(pending&&exact(f.ordinary,committed))stage("GTK_FOCUS_RAW_PREEDIT_LOSS_BLOCKER");
    else goto done;
    if(!type(&f,f.password,"ghbdtn ghbdtn ")||!exact(f.password,"ghbdtn ghbdtn "))goto done;
    stage("GTK_PASSWORD_LITERAL");
    stage("GTK_PRIVATE_WIDGET_NO_STALE_PREEDIT");
    rc=11;
    if(!focus_widget(&f,f.unverified,TRUE)||!type(&f,f.unverified,"ghbdtn ghbdtn ")||
       !exact(f.unverified,"ghbdtn ghbdtn "))goto done;
    stage("GTK_NO_SPELLCHECK_LITERAL");
    rc=12;
    if(!focus_widget(&f,f.ordinary,TRUE))goto done;
    if(!type(&f,f.ordinary,"hello ")||!exact(f.ordinary,"hello "))goto done;
    if(!type(&f,f.ordinary,"ghbdtn "))goto done;
    if(exact(f.ordinary,"hello привет "))stage("GTK_REFOCUS_EXACT_RUST_CORRECTION");
    else if(exact(f.ordinary,"hello ghbdtn "))stage("GTK_REFOCUS_LITERAL_METADATA_UNVERIFIED");
    else goto done;
    // The host (our synthetic GTK widget) changes its own metadata.
    // The engine must never manufacture authorization merely on re-focus.
    rc=13;
    gtk_entry_set_text(GTK_ENTRY(f.ordinary),"");
    gtk_editable_set_position(GTK_EDITABLE(f.ordinary),-1);
    pump(20);gtk_entry_set_input_hints(GTK_ENTRY(f.ordinary),GTK_INPUT_HINT_NO_SPELLCHECK);
    pump(45);
    if(!own_focus(&f,f.ordinary)||!type(&f,f.ordinary,"ghbdtn ghbdtn ")||
       !exact(f.ordinary,"ghbdtn ghbdtn "))goto done;
    stage("GTK_HOST_METADATA_NO_SPELLCHECK_LITERAL");
    rc=14;
    gtk_entry_set_text(GTK_ENTRY(f.ordinary),"");
    gtk_editable_set_position(GTK_EDITABLE(f.ordinary),-1);
    pump(20);gtk_entry_set_input_hints(GTK_ENTRY(f.ordinary),GTK_INPUT_HINT_SPELLCHECK);
    pump(45);
    if(!own_focus(&f,f.ordinary)||!type(&f,f.ordinary,"hello ")||
       !exact(f.ordinary,"hello ")||!type(&f,f.ordinary,"ghbdtn "))goto done;
    if(exact(f.ordinary,"hello привет "))stage("GTK_HOST_METADATA_FRESH_REARM_CORRECTION");
    else if(exact(f.ordinary,"hello ghbdtn "))stage("GTK_HOST_METADATA_FRESH_REARM_LITERAL");
    else goto done;
    stage("GTK_SYNTHETIC_WIDGET_FIXTURE_COMPLETE");rc=0;
done:
    gtk_widget_destroy(f.window);pump(20);g_object_unref(bus);
    if(rc)fprintf(stderr,"GTK_FIXTURE_FAILED_STAGE_%d\n",rc);
    return rc;
}
