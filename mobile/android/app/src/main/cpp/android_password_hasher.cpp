#include "android_password_hasher.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace deunic::android {
namespace {

constexpr std::size_t kSaltSize = 16;
constexpr std::size_t kHashSize = 32;
constexpr uint32_t kIterations = 210000;

uint32_t rotate_left(uint32_t value, uint32_t bits) {
    return (value << bits) | (value >> (32 - bits));
}

void sha256_transform(std::array<uint32_t, 8>& state, const uint8_t* block) {
    static constexpr uint32_t k[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,
        0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,
        0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,
        0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,
        0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,
        0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,
        0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };
    std::array<uint32_t, 64> w{};
    for (int i = 0; i < 16; ++i) {
        w[i] = (uint32_t(block[i * 4]) << 24) | (uint32_t(block[i * 4 + 1]) << 16)
             | (uint32_t(block[i * 4 + 2]) << 8) | block[i * 4 + 3];
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = rotate_left(w[i-15], 25) ^ rotate_left(w[i-15], 14) ^ (w[i-15] >> 3);
        uint32_t s1 = rotate_left(w[i-2], 15) ^ rotate_left(w[i-2], 13) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    auto a = state[0], b = state[1], c = state[2], d = state[3];
    auto e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; ++i) {
        uint32_t s1 = rotate_left(e,26) ^ rotate_left(e,21) ^ rotate_left(e,7);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + k[i] + w[i];
        uint32_t s0 = rotate_left(a,30) ^ rotate_left(a,19) ^ rotate_left(a,10);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
    state[4]+=e; state[5]+=f; state[6]+=g; state[7]+=h;
}

std::vector<uint8_t> sha256(const uint8_t* data, size_t size) {
    std::array<uint32_t,8> state = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    size_t padded = size + 1;
    while ((padded % 64) != 56) ++padded;
    padded += 8;
    std::vector<uint8_t> block(padded, 0);
    std::memcpy(block.data(), data, size);
    block[size] = 0x80;
    uint64_t bits = uint64_t(size) * 8;
    for (int i=0;i<8;++i) block[padded-1-i] = uint8_t(bits >> (i*8));
    for (size_t i=0;i<padded;i+=64) sha256_transform(state, block.data()+i);
    std::vector<uint8_t> out(32);
    for (int i=0;i<8;++i) {
        out[i*4]=(state[i]>>24)&255; out[i*4+1]=(state[i]>>16)&255;
        out[i*4+2]=(state[i]>>8)&255; out[i*4+3]=state[i]&255;
    }
    return out;
}

std::vector<uint8_t> hmac_sha256(const std::vector<uint8_t>& key, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> k=key;
    if(k.size()>64) k=sha256(k.data(),k.size());
    k.resize(64,0);
    std::vector<uint8_t> inner(64,0x36), outer(64,0x5c);
    for(size_t i=0;i<64;++i){ inner[i]^=k[i]; outer[i]^=k[i]; }
    inner.insert(inner.end(),data.begin(),data.end());
    auto inner_hash=sha256(inner.data(),inner.size());
    outer.insert(outer.end(),inner_hash.begin(),inner_hash.end());
    return sha256(outer.data(),outer.size());
}

std::vector<uint8_t> pbkdf2_hmac_sha256(std::string_view password, const std::vector<uint8_t>& salt, uint32_t iterations) {
    std::vector<uint8_t> password_bytes(password.begin(),password.end());
    std::vector<uint8_t> result(32), u(32), data=salt;
    data.push_back(0); data.push_back(0); data.push_back(0); data.push_back(1);
    u=hmac_sha256(password_bytes,data);
    result=u;
    for(uint32_t i=1;i<iterations;++i){ u=hmac_sha256(password_bytes,u); for(size_t j=0;j<32;++j) result[j]^=u[j]; }
    return result;
}

std::vector<uint8_t> random_bytes(size_t size) {
    std::vector<uint8_t> result(size);
    FILE* random = fopen("/dev/urandom","rb");
    if(!random || fread(result.data(),1,size,random)!=size){ if(random) fclose(random); throw std::runtime_error("Random salt unavailable"); }
    fclose(random);
    return result;
}

} // namespace

PasswordHash AndroidPasswordHasher::hash(std::string_view password) const {
    auto salt=random_bytes(kSaltSize);
    return {salt,pbkdf2_hmac_sha256(password,salt,kIterations)};
}

bool AndroidPasswordHasher::verify(std::string_view password,const PasswordHash& expected) const {
    if(expected.salt.size()!=kSaltSize||expected.digest.size()!=kHashSize) return false;
    auto actual=pbkdf2_hmac_sha256(password,expected.salt,kIterations);
    uint8_t diff=0; for(size_t i=0;i<actual.size();++i) diff |= actual[i]^expected.digest[i];
    return diff==0;
}

} // namespace deunic::android
