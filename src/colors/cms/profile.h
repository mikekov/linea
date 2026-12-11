// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 *
 * Authors: see git history
 *
 * Copyright (C) 2023 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_COLORS_CMS_PROFILE_H
#define SEEN_COLORS_CMS_PROFILE_H

#include <cassert>
#include <memory>
#include <string>
#include <vector>
#include <lcms2.h> // cmsHPROFILE

namespace Inkscape::Colors::CMS {

class Profile {
public:
    static std::shared_ptr<Profile> create(cmsHPROFILE handle, std::string path = "", bool in_home = false);
    static std::shared_ptr<Profile> create_from_copy(cmsHPROFILE handle);
    static std::shared_ptr<Profile> create_from_uri(std::string path, bool in_home = false);
    static std::shared_ptr<Profile> create_from_data(const std::string& contents);

    /* LittleCMS based identity profiles */
    static std::shared_ptr<Profile> create_gray();
    static std::shared_ptr<Profile> create_srgb();
    static std::shared_ptr<Profile> create_linearrgb();
    static std::shared_ptr<Profile> create_xyz65();
    static std::shared_ptr<Profile> create_xyz50();
    static std::shared_ptr<Profile> create_lab();

    static bool sortByName(const std::shared_ptr<Profile>& p1, const std::shared_ptr<Profile>& p2) {
        return p1->getName() < p2->getName();
    }
    static bool sortById(const std::shared_ptr<Profile>& p1, const std::shared_ptr<Profile>& p2) {
        return p1->_id < p2->_id;
    }

    Profile(cmsHPROFILE handle, std::string path, bool in_home);
    ~Profile() { cmsCloseProfile(_handle); }
    Profile(const Profile&) = delete;
    Profile& operator = (const Profile&) = delete;
    bool operator == (const Profile& other) const { return _checksum == other._checksum; }

    cmsHPROFILE getHandle() const { return _handle; }
    const std::string& getPath() const { return _path; }
    bool inHome() const { return _in_home; }

    bool isForDisplay() const;
    const std::string& getId() const { return _id; }
    const std::string& getChecksum() const { return _checksum; }
    std::string getName(bool sanitize = false) const;
    unsigned int getSize() const;
    cmsColorSpaceSignature getColorSpace() const;
    cmsProfileClassSignature getProfileClass() const;

    static bool isIccFile(const std::string& filepath);
    std::string dumpBase64() const;
    std::vector<unsigned char> dumpData() const { return dumpData(_handle); }
    static std::vector<unsigned char> dumpData(cmsHPROFILE profile);

private:
    cmsHPROFILE _handle;
    std::string _path;
    std::string _id;
    std::string _checksum;
    bool _in_home = false;

public:
    std::string get_id() const;
    std::string generate_id() const;
    std::string generate_checksum() const;
};

class CmsProfileError : public std::exception {
public:
    CmsProfileError(std::string&& msg)
        : _msg(std::move(msg)) {}
    const char* what() const noexcept override { return _msg.c_str(); }

private:
    std::string _msg;
};

} // namespace Inkscape::Colors::CMS

#endif // SEEN_COLORS_CMS_PROFILE_H
