/* Run the production foreground checks and timing sequence without LIPC. */
static struct {
    const char *apps[16],*view;
    int reads,starts,missing,reject,elapsed,slow,asleep;
} guide_fixture;

static int guide_available(void) { return !guide_fixture.missing && !storage_active(); }
static void guide_pause(unsigned ms) { guide_fixture.elapsed+=(int)ms; }
static long long guide_now(void) { return guide_fixture.elapsed; }
static int guide_call(enum GuideOp op,char *buf,size_t size)
{
    if (op==G_POWER) {
        if (guide_fixture.asleep==2) return 0;
        snprintf(buf,size,"%s",guide_fixture.asleep?"screenSaver":"active");
        return 1;
    }
    if (guide_fixture.slow) guide_fixture.elapsed+=250;
    if (op==G_START) {
        guide_fixture.starts++;
        return !guide_fixture.reject;
    }
    if (guide_fixture.reads>=16) return 0;
    const char *value=op==G_APP?guide_fixture.apps[guide_fixture.reads++]:guide_fixture.view;
    if (!value || strlen(value)>=size) return 0;
    strcpy(buf,value);
    return 1;
}
