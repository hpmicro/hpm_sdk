# Copyright (c) 2021-2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

import os
import re
import sys
import subprocess
import shutil
import hashlib
import ctypes

sys.path.append(os.path.dirname(sys.argv[0]))
import get_board_info
import get_app_info

SOC_IP_FEATURE_FILE_NAME="hpm_soc_ip_feature.h"
SOC_IP_FEATURE_PREFIX="HPM_IP_FEATURE_"

def is_sdk_sample(sdk_base, app_path):
    return re.match(r'^' + re.escape(sdk_base) + r'/samples/', re.sub(r'\\', '/', app_path))

def get_soc_ip_feature_list(sdk_base, soc_series, soc_name):
    soc_ip_feature_file = os.path.join(sdk_base, "soc", soc_series, soc_name, SOC_IP_FEATURE_FILE_NAME)
    feature_list = []
    if os.path.exists(soc_ip_feature_file):
        with open(soc_ip_feature_file, 'r', encoding='utf-8', errors='ignore') as stream:
            for line in stream.readlines():
                regex_result = re.match(r'^#define\s+(%s.*)\s+1' % SOC_IP_FEATURE_PREFIX, line)
                if regex_result:
                    feature_list.append(regex_result.group(1))
        stream.close()
    return feature_list


def check_ip_dependency(sdk_base, soc_name, app_dependency):
    soc_series = get_board_info.get_soc_series_name(soc_name)
    # check ip dependency
    ip_list = get_board_info.get_soc_ip_list(soc_series, soc_name)

    feature_list = get_soc_ip_feature_list(sdk_base, soc_series, soc_name)
    board_features = board_cap.split(get_board_info.BOARD_FEATURE_DELIM)
    for dependency in app_dependency:
        found = False
        for term in dependency.split('||'):
            item = term.strip()
            negated = item.startswith('!ip_feature_')
            if negated:
                item = item[1:]
            if item.startswith('ip_feature_'):
                present = ("HPM_%s" % item).upper() in feature_list
                matches = present != negated
            else:
                matches = item in board_features or item in ip_list
            if matches:
                found = True
                break
        if not found:
            return False
    return True


if __name__ == "__main__":
    board_cap = get_board_info.get_info(sys.argv[1], get_board_info.BOARD_INFO_FEATURE_KEY)
    board_excluded_samples = get_board_info.get_info(sys.argv[1], get_board_info.BOARD_INFO_EXCLUDED_SAMPLES_KEY)
    soc_name = get_board_info.get_info(sys.argv[1], get_board_info.BOARD_INFO_SOC_KEY)
    app_yml = os.path.realpath(sys.argv[2])

    if not os.path.exists(app_yml) or board_cap is None:
        sys.exit(0)

    sdk_base = os.path.realpath(os.environ["HPM_SDK_BASE"])
    app_path = os.path.realpath(app_yml)

    if is_sdk_sample(sdk_base, os.path.dirname(app_path)):
        try:
            app_name = os.path.dirname(os.path.relpath(app_path, sdk_base))
            if app_name in board_excluded_samples.split(get_board_info.BOARD_FEATURE_DELIM):
                sys.exit(1)
        except Exception:
            # if application is not on the same drive with sdk_base, skip checking
            pass

    app_info = get_app_info.parse_app_yml(app_yml)

    # Check app dependency and IP dependency first
    app_dep = get_app_info.get_dependencies(app_info)
    if not app_dep:
        sys.exit(0)

    if not check_ip_dependency(sdk_base, soc_name, app_dep):
        sys.exit(1)

    sys.exit(0)
