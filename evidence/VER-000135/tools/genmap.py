#!/usr/bin/env python3
"""Writes the indirect-call map of the device's file-system stack for stackgraph.py (scratch, REQ-CHAT-20261206-009).
Conservative: every function of a layer that has indirect calls may call every callback of the layer below."""
import re, sys
sys.path.insert(0, ".")
import stackgraph
fns, order = stackgraph.parse(sys.argv[1])
names = [f.name for f in order]
out = []
def add(caller, callee): out.append("%s\t%s" % (caller, callee))
def ex(n): return "=" + n
# Arduino FS: the File / FS wrappers call the implementation through a shared_ptr
pairs = {"fs::FS::exists(char const*)": "VFSImpl::exists(char const*)", "fs::FS::open(char const*, char const*, bool)": "VFSImpl::open(char const*, char const*, bool)",
         "fs::FS::remove(char const*)": "VFSImpl::remove(char const*)", "fs::FS::rename(char const*, char const*)": "VFSImpl::rename(char const*, char const*)",
         "fs::FS::mkdir(char const*)": "VFSImpl::mkdir(char const*)",
         "fs::File::read(unsigned char*, unsigned int)": "VFSFileImpl::read(unsigned char*, unsigned int)",
         "fs::File::write(unsigned char const*, unsigned int)": "VFSFileImpl::write(unsigned char const*, unsigned int)",
         "fs::File::seek(unsigned long, fs::SeekMode)": "VFSFileImpl::seek(unsigned long, fs::SeekMode)", "fs::File::close()": "VFSFileImpl::close()",
         "fs::File::setBufferSize(unsigned int)": "VFSFileImpl::setBufferSize(unsigned int)", "fs::File::operator bool() const": "VFSFileImpl::operator bool()",
         "fs::File::size() const": "VFSFileImpl::size() const", "fs::File::isDirectory()": "VFSFileImpl::isDirectory()", "fs::File::flush()": "VFSFileImpl::flush()"}
for a, b in pairs.items():
    if a in names and b in names: add(ex(a), ex(b))
    else: print("missing", a, b, file=sys.stderr)
# a File going out of scope closes its implementation
for n in names:
    if n.startswith("std::_Sp_counted_ptr_inplace<VFSFileImpl") and n.endswith("_M_dispose()"): add(ex(n), "=VFSFileImpl::~VFSFileImpl()")
for n in names:
    if n in ("std::_Sp_counted_base<(__gnu_cxx::_Lock_policy)2>::_M_release()", "std::_Sp_counted_base<(__gnu_cxx::_Lock_policy)2>::_M_release_last_use()",
             "std::_Sp_counted_base<(__gnu_cxx::_Lock_policy)2>::_M_release_last_use_cold()"):
        for d in names:
            if d.startswith("std::_Sp_counted_ptr_inplace<VFSFileImpl") and d.endswith("_M_dispose()"): add(ex(n), ex(d))
add("=VFSFileImpl::~VFSFileImpl()", "=VFSFileImpl::close()")
# the application's file system: the internal store is LittleFS
add("sot::ArduinoFileSystem::appendFile(", "=sot::LittleFsFileSystem::totalBytes()")
add("sot::ArduinoFileSystem::appendFile(", "=sot::LittleFsFileSystem::usedBytes()")
add("sot::ArduinoFileSystem::writeFile(", "=sot::LittleFsFileSystem::totalBytes()")
add("sot::ArduinoFileSystem::writeFile(", "=sot::LittleFsFileSystem::usedBytes()")
# newlib stdio: a FILE's read / write / seek / close
for caller, cbs_ in (("__sflush_r", ("__swrite", "__sseek")), ("__sfvwrite_r", ("__swrite",)), ("__srefill_r", ("__sread",)), ("_fseeko_r", ("__sseek",)),
                     ("_fclose_r", ("__sclose",)), ("_fread_r", ("__sread",)), ("_ftello_r", ("__sseek",)), ("__swsetup_r", ()), ("_fflush_r", ())):
    for d in cbs_:
        if caller in names and d in names: add(ex(caller), ex(d))
# the VFS: littlefs
for sys_, impl in (("_open_r", "vfs_littlefs_open"), ("_write_r", "vfs_littlefs_write"), ("_read_r", "vfs_littlefs_read"), ("_lseek_r", "vfs_littlefs_lseek"),
                   ("_close_r", "vfs_littlefs_close"), ("_fstat_r", "vfs_littlefs_fstat"), ("_stat_r", "vfs_littlefs_stat"), ("_unlink_r", "vfs_littlefs_unlink"),
                   ("_rename_r", "vfs_littlefs_rename")):
    add(ex(sys_), ex(impl))
# littlefs: the block device and its traversal callbacks, each where littlefs calls it
have = set(names)
spec = {"lfs_bd_read": ["littlefs_esp_part_read"], "lfs_bd_flush": ["littlefs_esp_part_write"], "lfs_bd_sync": ["littlefs_esp_part_sync"],
        "lfs_fs_traverse_": ["lfs_alloc_lookahead", "lfs_fs_size_count", "lfs_fs_parent_hasorphan"],
        "lfs_dir_traverse": ["lfs_dir_commit_size", "lfs_dir_commit_commit", "lfs_dir_traverse_filter"],
        "lfs_dir_fetchmatch": ["lfs_dir_find_match", "lfs_fs_parent_match"]}
for f in order:
    if f.name.startswith("lfs_") and f.indirect:
        base = f.name.split("$")[0]
        tg = spec.get(base, ["littlefs_esp_part_erase", "littlefs_esp_part_sync", "littlefs_esp_part_read", "littlefs_esp_part_write"])
        for d in tg:
            if d in have: add(ex(f.name), ex(d))
# the flash driver: entry -> chip driver (by rank) -> host driver; the OS functions
host = [n for n in names if re.match(r"^(spi_flash_hal_[a-z_]+|memspi_host_[a-z_]+)$", n)]
osf = [n for n in names if n in ("spi1_start", "spi1_end", "spi_flash_os_yield", "spi_flash_os_check_yield", "delay_us", "get_buffer_malloc", "release_buffer_malloc",
                                 "main_flash_region_protected", "main_flash_op_status")]
def rank(n):
    m = re.match(r"^spi_flash_chip_[a-z0-9]+_(.*)$", n)
    if not m: return None
    op = m.group(1)
    if op in ("read", "write", "erase_sector", "erase_block", "erase_chip", "write_encrypted", "detect_size", "probe", "reset", "read_unique_id"): return 1
    if op in ("page_program",): return 2
    if op in ("set_write_protect", "get_write_protect", "config_host_io_mode", "set_io_mode", "get_io_mode", "suspend_cmd_conf", "get_caps"): return 3
    return 4
skip = ("get_io_mode", "set_io_mode", "read_unique_id", "detect_size", "probe", "reset", "get_caps", "suspend_cmd_conf", "erase_chip", "write_encrypted",
        "read_unique_id_none", "timeout")
chip = [n for n in names if rank(n) and not n.endswith(skip)]
soft = [n for n in osf if n in ("delay_us", "spi_flash_os_check_yield", "spi_flash_os_yield")]
for f in order:
    if not f.indirect: continue
    if re.match(r"^(spiflash_start_default|spiflash_end_default|spiflash_start_core|spiflash_end_core|flash_end_flush_cache)$", f.name):
        for d in osf: add(ex(f.name), ex(d))
    elif re.match(r"^esp_flash_[a-z_]+$", f.name):
        for d in osf + [c for c in chip if rank(c) in (1, 3, 4)]: add(ex(f.name), ex(d))
    elif rank(f.name):
        r = rank(f.name)
        nxt = (2, 3, 4) if r == 1 else (4,) if r in (2, 3) else ()
        for d in soft + host + [c for c in chip if rank(c) in nxt]: add(ex(f.name), ex(d))
    elif f.name.startswith("spi_flash_common_"):
        for d in host + [c for c in chip if rank(c) == 4]: add(ex(f.name), ex(d))
    elif re.match(r"^memspi_host_", f.name):
        for d in [h for h in host if h.startswith("spi_flash_hal_")]: add(ex(f.name), ex(d))
print("\n".join(out))
