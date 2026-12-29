// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <miniz.h>
#include <string>
inline bool maker_file_ok(const char* path) {
    mz_zip_archive z{};
    if (!mz_zip_reader_init_file(&z,path,0)) return false;
    bool ok = z.m_archive_size <= 512ULL*1024*1024 && z.m_total_files <= 10000;
    mz_uint64 remaining = 2048ULL*1024*1024;
    for (mz_uint i=0;ok && i<z.m_total_files;++i) {
        mz_zip_archive_file_stat st{};
        if (!mz_zip_reader_file_stat(&z,i,&st) || st.m_uncomp_size > remaining) { ok=false; break; }
        remaining -= st.m_uncomp_size;
        std::string entry(st.m_filename);
        ok = !entry.empty() && entry.front()!='/' && entry.find("../")==std::string::npos && entry.find('\\')==std::string::npos;
    }
    for (const char* entry : {"[Content_Types].xml","_rels/.rels","3D/3dmodel.model"})
        ok = ok && mz_zip_reader_locate_file(&z,entry,nullptr,0)>=0;
    ok = ok && mz_zip_validate_archive(&z,0);
    mz_zip_reader_end(&z);
    return ok;
}
