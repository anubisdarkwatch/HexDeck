#pragma once
// Updates over Wi-Fi. The installer site publishes ota.txt, one line per board:
//   <key> <version> <app bytes> <app SHA-256> <merged firmware file>
// The merged file is the one the USB installer uses. Its first 64 KB hold the
// bootloader and settings, so only what follows is written, to the spare app
// slot. The board switches slots after the size and SHA-256 match, and the
// bootloader returns to the old slot if the new version does not start.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ota {
constexpr uint32_t AppOffset=0x10000;
constexpr char Site[]="https://anubisdarkwatch.github.io/HexDeck/";
constexpr char ListHeader[]="hexdeck-ota 1\n";
struct Release { char version[16], sha[65], file[80]; uint32_t size; };

inline bool version(const char *s,int v[3]) {
    char tail;
    return sscanf(s,"%3d.%3d.%3d%c",v,v+1,v+2,&tail)==3 && v[0]>=0 && v[1]>=0 && v[2]>=0;
}
inline bool newer(const char *offered,const char *current) {
    int a[3],b[3];
    if (!version(offered,a) || !version(current,b)) return false;
    for (int i=0;i<3;++i) if (a[i]!=b[i]) return a[i]>b[i];
    return false;
}
// The names go into a URL, so allow only what the release files use.
inline bool plain(const char *s,const char *extra) {
    for (;*s;++s) if (!((*s>='0' && *s<='9') || (*s>='a' && *s<='z') || (*s>='A' && *s<='Z') || strchr(extra,*s))) return false;
    return true;
}
inline bool find(const char *list,const char *key,Release &out) {
    if (strncmp(list,ListHeader,sizeof(ListHeader)-1)) return false;
    const size_t n=strlen(key);
    for (const char *line=list;line;line=strchr(line,'\n')) {
        if (*line=='\n') ++line;
        if (strncmp(line,key,n) || line[n]!=' ') continue;
        Release r{}; unsigned long size=0;
        if (sscanf(line+n," %15[^ \n] %lu %64[^ \n] %79[^ \r\n]",r.version,&size,r.sha,r.file)!=4) return false;
        int v[3]; size_t end=strlen(r.file);
        if (!version(r.version,v) || size<0x10000 || size>0x640000 || strlen(r.sha)!=64 ||
            strspn(r.sha,"0123456789abcdef")!=64 || !plain(r.file,"._-") || end<5 || strcmp(r.file+end-4,".bin")) return false;
        r.size=size; out=r;
        return true;
    }
    return false;
}
// A server may ignore the range request and send the file from its start.
struct Skip {
    uint32_t left;
    // Returns how many bytes at the front of this chunk to drop.
    size_t operator()(size_t n) { size_t k=n<left?n:left; left-=k; return k; }
};
enum class State { Idle, Checking, Current, Available, Installing, Done, Failed };
}

#ifdef ARDUINO
#include <atomic>
#include <esp_ota_ops.h>
#ifdef HEXDECK_OTA
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <mbedtls/sha256.h>
#endif
// Arduino would accept a new version before it has drawn anything. Wait for settle().
extern "C" bool verifyRollbackLater() { return true; }
namespace ota {
inline std::atomic<State> state{State::Idle};
inline std::atomic<int> percent{0};
inline std::atomic<const char*> problem{""};
inline Release release{};

inline bool onTrial() {
    esp_ota_img_states_t s;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(),&s)==ESP_OK && s==ESP_OTA_IMG_PENDING_VERIFY;
}
// Keep a new version once it has run for a while; until then a restart undoes it.
inline void settle(uint32_t now) {
    static bool done=false;
    if (done || now<12000) return;
    done=true;
    if (onTrial()) esp_ota_mark_app_valid_cancel_rollback();
}
inline void undo() { if (onTrial()) esp_ota_mark_app_invalid_rollback_and_reboot(); }

#ifdef HEXDECK_OTA
inline void fail(const char *why) { problem=why; state=State::Failed; }
// Opens an HTTPS address with the server's certificate checked. Redirects are refused.
struct Download {
    esp_http_client_handle_t client=nullptr;
    int64_t length=0;
    int status=0;
    bool open(const char *file,const char *range) {
        char url[180];
        snprintf(url,sizeof(url),"%s%s",Site,file);
        esp_http_client_config_t cfg{};
        cfg.url=url; cfg.crt_bundle_attach=esp_crt_bundle_attach;
        cfg.timeout_ms=15000; cfg.disable_auto_redirect=true; cfg.buffer_size=2048;
        cfg.user_agent="HEXDECK";
        client=esp_http_client_init(&cfg);
        if (!client) return false;
        if (range) esp_http_client_set_header(client,"Range",range);
        if (esp_http_client_open(client,0)!=ESP_OK) return false;
        length=esp_http_client_fetch_headers(client);
        status=esp_http_client_get_status_code(client);
        return true;
    }
    int read(void *to,int n) { return esp_http_client_read(client,static_cast<char*>(to),n); }
    ~Download() { if (client) esp_http_client_cleanup(client); }
};
inline void check() {
    static char list[2048];
    size_t used=0;
    {
        Download d;
        if (!d.open("ota.txt",nullptr)) { fail("Could not reach the update site."); return; }
        if (d.status!=200) { fail("The update site did not answer as expected."); return; }
        for (int n;used<sizeof(list)-1 && (n=d.read(list+used,sizeof(list)-1-used))>0;) used+=n;
    }
    list[used]=0;
    if (!find(list,HEXDECK_OTA,release)) { fail("No release is listed for this board."); return; }
    state=newer(release.version,HEXDECK_VERSION)?State::Available:State::Current;
}
inline void install() {
    const auto *slot=esp_ota_get_next_update_partition(nullptr);
    if (!slot || slot==esp_ota_get_running_partition() || release.size>slot->size) {
        fail("No spare app slot. Install once over USB."); return;
    }
    char path[100], range[32];
    snprintf(path,sizeof(path),"firmware/%s",release.file);
    snprintf(range,sizeof(range),"bytes=%lu-",(unsigned long)AppOffset);
    Download d;
    if (!d.open(path,range)) { fail("Could not reach the update site."); return; }
    if (d.status!=206 && d.status!=200) { fail("The update file is not available."); return; }
    Skip skip{d.status==200?AppOffset:0};
    if (d.length!=int64_t(release.size)+skip.left) { fail("The update file has the wrong size."); return; }
    constexpr int Chunk=4096;
    auto *buf=static_cast<uint8_t*>(heap_caps_malloc(Chunk,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    if (!buf) { fail("Not enough memory. Restart and try again."); return; }
    esp_ota_handle_t handle=0;
    mbedtls_sha256_context sum;
    mbedtls_sha256_init(&sum); mbedtls_sha256_starts(&sum,0);
    const char *why=esp_ota_begin(slot,OTA_WITH_SEQUENTIAL_WRITES,&handle)==ESP_OK?nullptr:"Could not prepare the app slot.";
    const bool begun=!why;
    uint32_t got=0;
    for (unsigned k=0;!why && got<release.size;++k) {
        int n=d.read(buf,Chunk);
        if (n<=0) { why="The download stopped. Nothing was changed."; break; }
        size_t drop=skip(n), use=n-drop;
        if (use>release.size-got) use=release.size-got;
        if (!use) continue;
        mbedtls_sha256_update(&sum,buf+drop,use);
        if (esp_ota_write(handle,buf+drop,use)!=ESP_OK) why="Writing failed. Nothing was changed.";
        got+=use;
        percent=int(uint64_t(got)*100/release.size);
        if (k%8==7) vTaskDelay(1);
    }
    uint8_t digest[32]; char hex[65];
    mbedtls_sha256_finish(&sum,digest); mbedtls_sha256_free(&sum);
    free(buf);
    for (int i=0;i<32;++i) snprintf(hex+2*i,3,"%02x",digest[i]);
    if (!why && strcmp(hex,release.sha)) why="The download was damaged. Nothing was changed.";
    if (why) { if (begun) esp_ota_abort(handle); fail(why); return; }
    // esp_ota_end() also checks the image itself and that it is for this chip.
    if (esp_ota_end(handle)!=ESP_OK || esp_ota_set_boot_partition(slot)!=ESP_OK) {
        fail("The new version did not pass its check."); return;
    }
    state=State::Done;
}
inline void work(void *) {
    if (state==State::Installing) install(); else check();
    vTaskDelete(nullptr);
}
inline void start(State what) {
    if (state==State::Checking || state==State::Installing || state==State::Done) return;
    percent=0; state=what;
    // A TLS connection needs one large block, which Bluetooth may be holding.
    if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)<40000 ||
        xTaskCreatePinnedToCore(work,"ota",10240,nullptr,1,nullptr,0)!=pdPASS)
        fail("Not enough memory. Restart, join Wi-Fi, try again.");
}
#endif
}
#endif
