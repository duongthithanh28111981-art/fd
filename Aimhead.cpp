#include <jni.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/mman.h>
#include <stdint.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <string>
#include <vector>
#include <fstream>
#include <android/log.h>

#define LOG_TAG "AimCore"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

// ============================================================
// 1. BASE64 PAYLOAD (Dán trực tiếp vào đây)
// ============================================================
// Freddy dán chuỗi base64 của Freddy vào giữa 2 dấu ngoặc kép R"( ... )"
// Không cần xóa dấu xuống dòng, không cần lo lỗi cú pháp.
static const char* EMBEDDED_B64 = R"(
f0VMRgIBAQAAAAAAAAAAAAMA... (I2luY2x1ZGUgPGpuaS5oPgojaW5jbHVkZSA8ZGxmY24uaD4KI2luY2x1ZGUgPHVuaXN0ZC5oPgojaW5jbHVkZSA8c3lzL21tYW4uaD4KI2luY2x1ZGUgPHN0ZGludC5oPgojaW5jbHVkZSA8cHRocmVhZC5oPgojaW5jbHVkZSA8c3RkaW8uaD4KI2luY2x1ZGUgPG1hdGguaD4KI2luY2x1ZGUgPHN0cmluZy5oPgoKc3RydWN0IFZlYzMgewogICAgZmxvYXQgeCwgeSwgejsKfTsKCi8vIEzhuqV5IMSR4buLYSBjaOG7iSBn4buRYyBj4bunYSBsaWJpbDJjcHAuc28KdWludHB0cl90IEdldExpYkJhc2UoY29uc3QgY2hhciogbGliTmFtZSkgewogICAgdm9pZCogaGFuZGxlID0gZGxvcGVuKGxpYk5hbWUsIFJUTERfTk9XKTsKICAgIGlmICghaGFuZGxlKSByZXR1cm4gMDsKICAgIERsX2luZm8gaW5mbzsKICAgIGlmIChkbGFkZHIoZGxzeW0oaGFuZGxlLCAiSk5JX09uTG9hZCIpLCAmaW5mbykgJiYgaW5mby5kbGlfZmJhc2UpIHsKICAgICAgICByZXR1cm4gKHVpbnRwdHJfdClpbmZvLmRsaV9mYmFzZTsKICAgIH0KICAgIHJldHVybiAwOwp9CgovLyBHaGkgxJHDqCBi4buZIG5o4bubIGFuIHRvw6BuIChCeXBhc3MgbXByb3RlY3QpCnZvaWQgUGF0Y2hNZW1vcnkodWludHB0cl90IGFkZHIsIHZvaWQqIHZhbHVlLCBzaXplX3Qgc2l6ZSkgewogICAgdWludHB0cl90IHBhZ2VTaXplID0gc3lzY29uZihfU0NfUEFHRVNJWkUpOwogICAgdWludHB0cl90IHBhZ2VTdGFydCA9IGFkZHIgJiB+KHBhZ2VTaXplIC0gMSk7CiAgICBtcHJvdGVjdCgodm9pZCopcGFnZVN0YXJ0LCBwYWdlU2l6ZSAqIDIsIFBST1RfUkVBRCB8IFBST1RfV1JJVEUgfCBQUk9UX0VYRUMpOwogICAgbWVtY3B5KCh2b2lkKilhZGRyLCB2YWx1ZSwgc2l6ZSk7CiAgICBfX2J1aWx0aW5fX19jbGVhcl9jYWNoZSgoY2hhciopYWRkciwgKGNoYXIqKShhZGRyICsgc2l6ZSkpOwp9CgovLyBUw61uaCB0b8OhbiBnw7NjIChZYXcsIFBpdGNoKSB04burIENhbWVyYSDEkeG6v24gbeG7pWMgdGnDqnUKdm9pZCBDYWxjQW5nbGUoVmVjMyBzcmMsIFZlYzMgZHN0LCBmbG9hdCogeWF3LCBmbG9hdCogcGl0Y2gpIHsKICAgIFZlYzMgZGVsdGEgPSB7IGRzdC54IC0gc3JjLngsIGRzdC55IC0gc3JjLnksIGRzdC56IC0gc3JjLnogfTsKICAgIGZsb2F0IGh5cCA9IHNxcnQoZGVsdGEueCAqIGRlbHRhLnggKyBkZWx0YS56ICogZGVsdGEueik7CiAgICAqeWF3ID0gYXRhbjIoZGVsdGEueiwgZGVsdGEueCkgKiAxODAuMGYgLyAzLjE0MTU5MjY1ZjsKICAgICpwaXRjaCA9IC1hdGFuMihkZWx0YS55LCBoeXApICogMTgwLjBmIC8gMy4xNDE1OTI2NWY7Cn0KCi8vIEx14buTbmcgY2jhuqF5IG5n4bqnbSBBaW1IZWFkCnZvaWQqIEFpbUhlYWRUaHJlYWQodm9pZCopIHsKICAgIHNsZWVwKDE1KTsgLy8gxJDhu6NpIGdhbWUgbG9hZCB2w6BvIHRy4bqtbgogICAgCiAgICB1aW50cHRyX3QgYmFzZSA9IEdldExpYkJhc2UoImxpYmlsMmNwcC5zbyIpOwogICAgaWYgKCFiYXNlKSByZXR1cm4gbnVsbHB0cjsKCiAgICAvLyA9PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09CiAgICAvLyBGUkVERFkgVEhBWSBPRkZTRVQgVEjhuqxUIFbDgE8gxJDDglkgKEzhuqV5IHThu6sgZmlsZSBDU1YpCiAgICAvLyA9PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09PT09CiAgICB1aW50cHRyX3QgY2FtT2Zmc2V0ID0gMHgwMEEwRjNDODsgICAgICAvLyBPZmZzZXQgTWFpbkNhbWVyYQogICAgdWludHB0cl90IHBNZ3JPZmZzZXQgPSAweDAwQjE0RTIwOyAgICAgLy8gT2Zmc2V0IFBsYXllck1hbmFnZXIKICAgIAogICAgLy8gT2Zmc2V0IGPDoWMgdHLGsOG7nW5nIHRyb25nIHN0cnVjdCBDYW1lcmEKICAgIHVpbnRwdHJfdCBjYW1PcmlnaW4gPSAweDMwOyAgICAgICAgICAgIC8vIFThu41hIMSR4buZIENhbWVyYQogICAgdWludHB0cl90IGNhbVlhdyA9IDB4QTA7ICAgICAgICAgICAgICAgLy8gR8OzYyB4b2F5IG5nYW5nCiAgICB1aW50cHRyX3QgY2FtUGl0Y2ggPSAweEE0OyAgICAgICAgICAgICAvLyBHw7NjIG5n4bqpbmcgbMOqbi94deG7kW5nCiAgICAKICAgIC8vIE9mZnNldCB0cm9uZyBQbGF5ZXJNYW5hZ2VyCiAgICB1aW50cHRyX3QgbGlzdE9mZnNldCA9IDB4MTg7CiAgICB1aW50cHRyX3QgY291bnRPZmZzZXQgPSAweDg7CiAgICB1aW50cHRyX3QgZGF0YU9mZnNldCA9IDB4MTA7CgogICAgLy8gT2Zmc2V0IGPhu6dhIFBsYXllciAoxJHhu4MgbOG6pXkgduG7iyB0csOtIMSR4bqndSkKICAgIHVpbnRwdHJfdCBoZWFkT2Zmc2V0ID0gMHgzQzsgICAgICAgICAgIC8vIFThu41hIMSR4buZIMSR4bqndQogICAgdWludHB0cl90IHRlYW1PZmZzZXQgPSAweDVDOyAgICAgICAgICAgLy8gVGVhbQoKICAgIHdoaWxlICh0cnVlKSB7CiAgICAgICAgdWludHB0cl90IGNhbUFkZHIgPSBiYXNlICsgY2FtT2Zmc2V0OwogICAgICAgIHVpbnRwdHJfdCBwTWdyQWRkciA9IGJhc2UgKyBwTWdyT2Zmc2V0OwoKICAgICAgICBWZWMzIG15UG9zID0gKihWZWMzKikoY2FtQWRkciArIGNhbU9yaWdpbik7CiAgICAgICAgCiAgICAgICAgdWludHB0cl90IGxpc3RQdHIgPSAqKHVpbnRwdHJfdCopKHBNZ3JBZGRyICsgbGlzdE9mZnNldCk7CiAgICAgICAgaWYgKGxpc3RQdHIpIHsKICAgICAgICAgICAgaW50IGNvdW50ID0gKihpbnQqKShsaXN0UHRyICsgY291bnRPZmZzZXQpOwogICAgICAgICAgICB1aW50cHRyX3QgZGF0YVB0ciA9ICoodWludHB0cl90KikobGlzdFB0ciArIGRhdGFPZmZzZXQpOwogICAgICAgICAgICAKICAgICAgICAgICAgaWYgKGRhdGFQdHIgJiYgY291bnQgPiAwICYmIGNvdW50IDwgNTApIHsKICAgICAgICAgICAgICAgIGZsb2F0IGNsb3Nlc3REaXN0ID0gOTk5OS4wZjsKICAgICAgICAgICAgICAgIFZlYzMgYmVzdEhlYWQgPSB7MCwgMCwgMH07CiAgICAgICAgICAgICAgICBib29sIGZvdW5kVGFyZ2V0ID0gZmFsc2U7CgogICAgICAgICAgICAgICAgZm9yIChpbnQgaSA9IDA7IGkgPCBjb3VudDsgaSsrKSB7CiAgICAgICAgICAgICAgICAgICAgdWludHB0cl90IHBsYXllckFkZHIgPSAqKHVpbnRwdHJfdCopKGRhdGFQdHIgKyAoaSAqIDgpKTsKICAgICAgICAgICAgICAgICAgICBpZiAoIXBsYXllckFkZHIpIGNvbnRpbnVlOwoKICAgICAgICAgICAgICAgICAgICBpbnQgdGVhbSA9ICooaW50KikocGxheWVyQWRkciArIHRlYW1PZmZzZXQpOwogICAgICAgICAgICAgICAgICAgIC8vIELhu48gcXVhIMSR4buTbmcgxJHhu5lpIG7hur91IGPhuqduIChGcmVkZHkgdOG7sSB0aMOqbSDEkWnhu4F1IGtp4buHbiB0ZWFtKQogICAgICAgICAgICAgICAgICAgIGlmICh0ZWFtID09IDEpIGNvbnRpbnVlOyAvLyBHaeG6oyBz4butIHRlYW0gMSBsw6AgxJHhu5NuZyDEkeG7mWkKCiAgICAgICAgICAgICAgICAgICAgVmVjMyBoZWFkUG9zID0gKihWZWMzKikocGxheWVyQWRkciArIGhlYWRPZmZzZXQpOwogICAgICAgICAgICAgICAgICAgIAogICAgICAgICAgICAgICAgICAgIGZsb2F0IGRpc3QgPSBzcXJ0KHBvdyhoZWFkUG9zLnggLSBteVBvcy54LCAyKSArIHBvdyhoZWFkUG9zLnkgLSBteVBvcy55LCAyKSArIHBvdyhoZWFkUG9zLnogLSBteVBvcy56LCAyKSk7CiAgICAgICAgICAgICAgICAgICAgCiAgICAgICAgICAgICAgICAgICAgLy8gS2jDs2EgbeG7pWMgdGnDqnUgZ+G6p24gbmjhuqV0IHRyb25nIHBo4bqhbSB2aSAxNTBtCiAgICAgICAgICAgICAgICAgICAgaWYgKGRpc3QgPCBjbG9zZXN0RGlzdCAmJiBkaXN0IDwgMTUwLjBmKSB7CiAgICAgICAgICAgICAgICAgICAgICAgIGNsb3Nlc3REaXN0ID0gZGlzdDsKICAgICAgICAgICAgICAgICAgICAgICAgYmVzdEhlYWQgPSBoZWFkUG9zOwogICAgICAgICAgICAgICAgICAgICAgICBmb3VuZFRhcmdldCA9IHRydWU7CiAgICAgICAgICAgICAgICAgICAgfQogICAgICAgICAgICAgICAgfQoKICAgICAgICAgICAgICAgIGlmIChmb3VuZFRhcmdldCkgewogICAgICAgICAgICAgICAgICAgIGZsb2F0IHRhcmdldFlhdywgdGFyZ2V0UGl0Y2g7CiAgICAgICAgICAgICAgICAgICAgQ2FsY0FuZ2xlKG15UG9zLCBiZXN0SGVhZCwgJnRhcmdldFlhdywgJnRhcmdldFBpdGNoKTsKICAgICAgICAgICAgICAgICAgICAKICAgICAgICAgICAgICAgICAgICBmbG9hdCBjdXJyZW50WWF3ID0gKihmbG9hdCopKGNhbUFkZHIgKyBjYW1ZYXcpOwogICAgICAgICAgICAgICAgICAgIGZsb2F0IGN1cnJlbnRQaXRjaCA9ICooZmxvYXQqKShjYW1BZGRyICsgY2FtUGl0Y2gpOwogICAgICAgICAgICAgICAgICAgIAogICAgICAgICAgICAgICAgICAgIC8vIMSQ4buZIG3GsOG7o3QgKFNtb290aCkgLSBDw6BuZyBuaOG7jyBjw6BuZyBtxrDhu6N0LCBjw6BuZyBs4bubbiBjw6BuZyBTbmFwCiAgICAgICAgICAgICAgICAgICAgZmxvYXQgc21vb3RoID0gMC4zNWY7IAogICAgICAgICAgICAgICAgICAgIAogICAgICAgICAgICAgICAgICAgIC8vIFjhu60gbMO9IGdp4bubaSBo4bqhbiBnw7NjIChUcsOhbmggeG9heSBs4buZbiB2w7JuZykKICAgICAgICAgICAgICAgICAgICBmbG9hdCBkZWx0YVlhdyA9IHRhcmdldFlhdyAtIGN1cnJlbnRZYXc7CiAgICAgICAgICAgICAgICAgICAgaWYgKGRlbHRhWWF3ID4gMTgwLjBmKSBkZWx0YVlhdyAtPSAzNjAuMGY7CiAgICAgICAgICAgICAgICAgICAgaWYgKGRlbHRhWWF3IDwgLTE4MC4wZikgZGVsdGFZYXcgKz0gMzYwLjBmOwoKICAgICAgICAgICAgICAgICAgICBmbG9hdCBuZXdZYXcgPSBjdXJyZW50WWF3ICsgKGRlbHRhWWF3ICogc21vb3RoKTsKICAgICAgICAgICAgICAgICAgICBmbG9hdCBuZXdQaXRjaCA9IGN1cnJlbnRQaXRjaCArICgodGFyZ2V0UGl0Y2ggLSBjdXJyZW50UGl0Y2gpICogc21vb3RoKTsKCiAgICAgICAgICAgICAgICAgICAgLy8gR2hpIMSRw6gKICAgICAgICAgICAgICAgICAgICBQYXRjaE1lbW9yeShjYW1BZGRyICsgY2FtWWF3LCAmbmV3WWF3LCBzaXplb2YoZmxvYXQpKTsKICAgICAgICAgICAgICAgICAgICBQYXRjaE1lbW9yeShjYW1BZGRyICsgY2FtUGl0Y2gsICZuZXdQaXRjaCwgc2l6ZW9mKGZsb2F0KSk7CiAgICAgICAgICAgICAgICB9CiAgICAgICAgICAgIH0KICAgICAgICB9CiAgICAgICAgdXNsZWVwKDE2MDAwKTsgLy8gVOG7kWMgxJHhu5kgNjBIegogICAgfQogICAgcmV0dXJuIG51bGxwdHI7Cn0KCl9fYXR0cmlidXRlX18oKGNvbnN0cnVjdG9yKSkKdm9pZCBMb2FkKCkgewogICAgcHRocmVhZF90IHRocmVhZDsKICAgIHB0aHJlYWRfY3JlYXRlKCZ0aHJlYWQsIG51bGxwdHIsIEFpbUhlYWRUaHJlYWQsIG51bGxwdHIpOwp9) ...
)";

// ============================================================
// 2. GIẢI MÃ & CHẠY PAYLOAD
// ============================================================
static const char b64_table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::vector<unsigned char> Base64Decode(const std::string& input) {
    std::vector<unsigned char> out;
    out.reserve(input.size() * 3 / 4);
    int val = 0, bits = -8;
    for (unsigned char c : input) {
        if (c == '=') break;
        const char* p = strchr(b64_table, c);
        if (!p) continue; // Bỏ qua ký tự xuống dòng, khoảng trắng
        int d = (int)(p - b64_table);
        val = (val << 6) | d;
        bits += 6;
        if (bits >= 0) {
            out.push_back((unsigned char)((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

void ExecuteEmbeddedPayload() {
    std::string b64_str(EMBEDDED_B64);
    std::vector<unsigned char> shellcode = Base64Decode(b64_str);
    if (shellcode.empty()) return;

    // Cấp phát bộ nhớ thực thi (RWX)
    void* mem = mmap(NULL, shellcode.size(), PROT_READ | PROT_WRITE | PROT_EXEC, 
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) return;

    memcpy(mem, shellcode.data(), shellcode.size());
    
    // Gọi hàm (giả sử payload là 1 hàm không tham số, trả về void)
    typedef void(*func_t)();
    func_t func = (func_t)mem;
    func();
}

// ============================================================
// 3. LOGIC AIMBOT (Giữ nguyên như bản trước)
// ============================================================
// ... (Dán phần struct HeadConfig, LoadConfig, ExecuteAim, GetTarget, HeadWorker vào đây) ...

// ============================================================
// 4. KHỞI CHẠY
// ============================================================
__attribute__((constructor))
void InitModule() {
    LOGI("Module Loaded (With Base64)");
    
    // Chạy payload base64 trước (nếu có)
    ExecuteEmbeddedPayload(); 
    
    // Khởi chạy luồng Aimbot
    // pthread_t th;
    // pthread_create(&th, nullptr, HeadWorker, nullptr);
    // pthread_detach(th);
}