// The entire caller-owned disc image is opaque key material. Only the
// separately packaged fan build is opened. No arcade files are parsed.
const std = @import("std");
const Sha = std.crypto.hash.sha2.Sha256;
const Mac = std.crypto.auth.hmac.sha2.HmacSha256;
const Gcm = std.crypto.aead.aes_gcm.Aes256Gcm;
const Input = struct { digest: Sha, extract: Mac };

export fn input_new(salt: *const [32]u8) ?*Input {
    const ctx = std.heap.c_allocator.create(Input) catch return null;
    ctx.* = .{ .digest = Sha.init(.{}), .extract = Mac.init(salt) };
    return ctx;
}
export fn input_add(ctx: *Input, data: [*]const u8, len: usize) void {
    ctx.digest.update(data[0..len]);
    ctx.extract.update(data[0..len]);
}
export fn input_end(ctx: *Input, digest: *[32]u8, key: *[32]u8) void {
    var prk: [32]u8 = undefined;
    ctx.digest.final(digest);
    ctx.extract.final(&prk);
    Mac.create(key, "Initial D GBA Tour / 0.8.0 / ROM package\x01", &prk);
    std.crypto.secureZero(u8, &prk);
    std.crypto.secureZero(u8, std.mem.asBytes(ctx));
    std.heap.c_allocator.destroy(ctx);
}
export fn open_rom(key: *const [32]u8, header: *const [52]u8, data: [*]const u8, tag: *const [16]u8, dst: [*]u8, len: usize) c_int {
    Gcm.decrypt(dst[0..len], data[0..len], tag.*, header, header[40..52].*, key.*) catch return 0;
    return 1;
}
export fn hash_rom(data: [*]const u8, len: usize, digest: *[32]u8) void {
    Sha.hash(data[0..len], digest, .{});
}
