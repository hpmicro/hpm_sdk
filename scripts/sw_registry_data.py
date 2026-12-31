#!/usr/bin/env python3
# Copyright (c) 2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause
"""Curated third-party component registry (single source of truth).

Field values are evidence-backed by the inventory review
(.agent/docs/sw_registry_inventory_20260917-1432.md, tables 1 and 3) and the
closure-audit classification table
(.agent/docs/sw_registry_v2_closure_audit_20260918-0943.md, section 3).
Every version regex below was matched against the real component file before
transcription. Upstream URLs are taken from statements inside the vendored
copy (README / version.txt / CHANGELOG repo lines) where present; where the
copy states none, the canonical repository of the identified upstream project
is used when unambiguous, and NOASSERTION otherwise (never a fabricated URL).
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import Optional, Tuple


@dataclass(frozen=True)
class RegexRule:
    """Version extracted by a regex from one file inside the component.

    Covers tier A (source macros) and tier B (changelog heading). The pattern
    uses numbered capture groups only; ``order`` lists the group numbers to
    join with ``join`` to form the version string.
    """

    file: str                # relative to component dir, e.g. "src/include/lwip/init.h"
    pattern: str             # numbered capture groups only
    order: Tuple[str, ...]   # group numbers joined in this order, e.g. ("1", "2")
    expect: str              # human hint shown verbatim in error messages
    join: str = "."


@dataclass(frozen=True)
class VersionFileRule:
    """Version read from a VERSION file, per its evidenced sub-format."""

    style: str                    # "plain" | "named" | "kconfig" (Literal via str, 3.9-safe)
    name: Optional[str] = None    # "<component>:" line prefix for named style
    strip: str = ""               # leading token prefix to strip, e.g. "V" for ucos_iii
    file: str = "VERSION"         # relative to component dir; shared parent file -> "../VERSION"


@dataclass(frozen=True)
class ManualVersion:
    """Tier C fallback: curated version when no in-tree source can be parsed."""

    version: str
    reason: str


@dataclass(frozen=True)
class Entry:
    """One software registration unit (SDK-root-relative ``dir``)."""

    dir: str                     # "middleware/lwip" (SDK-root-relative)
    name: str                    # display name, e.g. "lwIP"
    originator: str              # upstream copyright entity, "Amazon.com, Inc."
    upstream: str                # upstream repo URL or "NOASSERTION"
    license_spdx: str            # SPDX ID, LicenseRef-*, or AND-expression
    license_location: str        # "file" | "header" | "override"
    license_file: Optional[str]  # required iff location=="file"
    version: object              # RegexRule | VersionFileRule | ManualVersion
    modified: str = "vendored, may contain adaptations"
    purl: Optional[str] = None   # pkg:github/owner/repo@version template, None if not constructible
    security_contact: Optional[str] = None   # advisory URL/email; CURATED TABLE ONLY (not in SPDX/md)
    baseline: Optional[str] = None           # full commit/tag if version is short form
    notes: str = ""              # required iff license_location=="override"
    parent: Optional[str] = None # SPDXRef slug of parent for nested CONTAINS


# ---------------------------------------------------------------------------
# Inventory table 1: single-directory pure third-party components.
# ---------------------------------------------------------------------------

ENTRIES: Tuple[Entry, ...] = (
    # Tier A (source macro). The macro is ahead of the ChangeLog top entry
    # (1.1.0), so the macro is authoritative (inventory).
    Entry(
        dir="middleware/agile_modbus", name="agile_modbus", originator="Ma Longwei",
        upstream="https://github.com/loogg/agile_modbus",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="inc/agile_modbus.h",
            pattern=r'#define\s+AGILE_MODBUS_VERSION_STRING\s+"AMB_(\d+\.\d+\.\d+)"',
            order=("1",),
            expect='#define AGILE_MODBUS_VERSION_STRING "AMB_1.1.4" (prefix '
                   "AMB_ stripped)",
        ),
        purl="pkg:github/loogg/agile_modbus@{v}",
    ),
    # Tier A (source macro). CHANGELOG top says "(git master)" snapshot;
    # the init.h macro is authoritative (inventory impact #6). The three
    # defines carry interleaved doxygen comment lines, so the groups are
    # separated by a lazy any-char gap instead of a bare newline.
    Entry(
        dir="middleware/lwip", name="lwIP",
        originator="Swedish Institute of Computer Science (Adam Dunkels)",
        upstream="https://github.com/lwip-tcpip/lwip",
        license_spdx="BSD-3-Clause", license_location="file", license_file="COPYING",
        version=RegexRule(
            file="src/include/lwip/init.h",
            pattern=(r"#define\s+LWIP_VERSION_MAJOR\s+(\d+)"
                     r"[\s\S]*?#define\s+LWIP_VERSION_MINOR\s+(\d+)"
                     r"[\s\S]*?#define\s+LWIP_VERSION_REVISION\s+(\d+)"),
            order=("1", "2", "3"),
            expect="#define LWIP_VERSION_MAJOR 2 / MINOR 1 / REVISION 2 "
                   "(three defines, interleaved doxygen comment lines)",
        ),        purl="pkg:github/lwip-tcpip/lwip@{v}",
    ),
    # Tier B (changelog heading). Evidence: CHANGELOG.md line 3. Upstream
    # confirmed by maintainer review (cherry-embedded org, Egahp).
    Entry(
        dir="middleware/cherryrb", name="cherryrb", originator="Egahp",
        upstream="https://github.com/cherry-embedded/CherryRB",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG.md",
            pattern=r"##\s*\[(\d+\.\d+\.\d+)\]",
            order=("1",),
            expect="## [1.0.0] - date",
        ),
    ),
    # Upstream URL stated in the component's own README line 5.
    Entry(
        dir="middleware/cherryusb", name="CherryUSB", originator="sakumisu",
        upstream="https://github.com/cherry-embedded/CherryUSB",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=VersionFileRule(style="kconfig"),        purl="pkg:github/cherry-embedded/CherryUSB@{v}",
    ),
    # Source headers (coremark.h, EEMBC 2018) are Apache-2.0; the LICENSE.md
    # next to them is the EEMBC CoreMark Acceptable Use Agreement governing
    # the COREMARK trademark, not the code copyright license.
    Entry(
        dir="middleware/coremark", name="CoreMark", originator="EEMBC",
        upstream="https://github.com/eembc/coremark",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version identifier in tree; coremark.md5 is a source "
                   "checksum, not a version (inventory)",
        ),
        purl="pkg:github/eembc/coremark@{v}",
        notes="code license Apache-2.0 per source headers; LICENSE.md is the "
              "EEMBC trademark Acceptable Use Agreement; upstream repo "
              "carries no release tags, version stays curated",
    ),
    # License terms live in the ff.c source header, no LICENSE file. FF_DEFINED
    # 86631 is a numeric revision ID; the version is the curated mapping into
    # the ChaN revision table (the raw ID feeds sourceInfo in the SPDX output).
    # Upstream is the ChaN site (non-GitHub, so no purl), confirmed by review.
    Entry(
        dir="middleware/fatfs", name="FatFs", originator="ChaN",
        upstream="https://elm-chan.org/fsw/ff/",
        license_spdx="LicenseRef-fatfs-chan", license_location="header",
        license_file=None,
        version=ManualVersion(
            version="R0.14b",
            reason="FF_DEFINED 86631 maps to R0.14b per ChaN revision table",
        ),    ),
    # Kernel-only vendoring; upstream named in Source/History.txt. Version
    # keeps the upstream "V" prefix as shipped in task.h.
    Entry(
        dir="middleware/FreeRTOS", name="FreeRTOS-Kernel",
        originator="Amazon.com, Inc.",
        upstream="https://github.com/FreeRTOS/FreeRTOS-Kernel",
        license_spdx="MIT", license_location="file", license_file="Source/LICENSE.md",
        version=RegexRule(
            file="Source/include/task.h",
            pattern=r'#define\s+tskKERNEL_VERSION_NUMBER\s+"(V\d+\.\d+\.\d+)"',
            order=("1",),
            expect='#define tskKERNEL_VERSION_NUMBER "V11.3.1" (file is task.h, '
                   "not tasks.h)",
        ),        purl="pkg:github/FreeRTOS/FreeRTOS-Kernel@{v}",
    ),
    # LICENSE.md self-describes a three-license combination (IJG for the
    # libjpeg API library, BSD-3-Clause for TurboJPEG API, Zlib as subset).
    Entry(
        dir="middleware/libjpeg-turbo", name="libjpeg-turbo",
        originator="D. R. Commander",
        upstream="https://github.com/libjpeg-turbo/libjpeg-turbo",
        license_spdx="BSD-3-Clause AND IJG AND Zlib", license_location="file",
        license_file="src/LICENSE.md",
        version=RegexRule(
            file="src/ChangeLog.md",
            pattern=r"^(\d+\.\d+\.\d+)",
            order=("1",),
            expect="first line is the version heading (e.g. 2.1.2) above the "
                   "==== rule",
        ),
        purl="pkg:github/libjpeg-turbo/libjpeg-turbo@{v}",
    ),
    # Date-style upstream versioning (no semver).
    Entry(
        dir="middleware/lodepng", name="lodepng", originator="Lode Vandevenne",
        upstream="https://github.com/lvandeve/lodepng",
        license_spdx="Zlib", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="lodepng.c",
            pattern=r'LODEPNG_VERSION_STRING\s*=\s*"(\d+)"',
            order=("1",),
            expect='const char* LODEPNG_VERSION_STRING = "20230410" (date-style)',
        ),
        purl="pkg:github/lvandeve/lodepng@{v}",
    ),
    # The LICENSE file self-describes dual licensing; users choose which
    # license they take the code under (inventory listed Apache-2.0 only,
    # the file text adds the GPL-2.0-or-later option).
    Entry(
        dir="middleware/mbedtls", name="Mbed TLS", originator="Arm Limited",
        upstream="https://github.com/Mbed-TLS/mbedtls",
        license_spdx="Apache-2.0 OR GPL-2.0-or-later", license_location="file",
        license_file="LICENSE",
        version=VersionFileRule(style="plain"),        purl="pkg:github/Mbed-TLS/mbedtls@{v}",
    ),
    # Repo URL and commit hash both stated in the component's own CHANGELOG.
    Entry(
        dir="middleware/minimp3", name="minimp3", originator="lieff",
        upstream="https://github.com/lieff/minimp3",
        license_spdx="CC0-1.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG",
            pattern=r"Commit Hash\s*:\s*([0-9a-f]{40})",
            order=("1",),
            expect="'Commit Hash : <40-hex>' (dated 2021.11.30)",
        ),
        purl="pkg:github/lieff/minimp3@{v}",
    ),
    # Adapted-BSD + ODVA EtherNet/IP trademark terms: no standard SPDX ID.
    # Repo URL and commit id both stated in the component's own version.txt.
    Entry(
        dir="middleware/opener", name="OpENer", originator="Rockwell Automation, Inc.",
        upstream="https://github.com/EIPStackGroup/OpENer",
        license_spdx="LicenseRef-opener-odva", license_location="file",
        license_file="license.txt",
        version=RegexRule(
            file="version.txt",
            pattern=r"commit id:\s*([0-9a-f]{40})",
            order=("1",),
            expect="'commit id: <40-hex>' under the repo URL line",
        ),
        purl="pkg:github/EIPStackGroup/OpENer@{v}",
    ),
    # The three defines carry interleaved comment lines, so the groups are
    # separated by a lazy any-char gap (same shape as lwip).
    Entry(
        dir="middleware/rtthread-nano", name="RT-Thread Nano",
        originator="RT-Thread Development Team",
        upstream="https://github.com/RT-Thread/rtthread-nano",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="include/rtdef.h",
            pattern=(r"#define\s+RT_VERSION\s+(\d+)"
                     r"[\s\S]*?#define\s+RT_SUBVERSION\s+(\d+)"
                     r"[\s\S]*?#define\s+RT_REVISION\s+(\d+)"),
            order=("1", "2", "3"),
            expect="#define RT_VERSION 4 / RT_SUBVERSION 1 / RT_REVISION 1 "
                   "(three defines, interleaved doc comments)",
        ),
        purl="pkg:github/RT-Thread/rtthread-nano@{v}",
    ),
    # SEGGER friendly 1-clause license (LICENSE.md); version is the SVN
    # revision embedded in the file header comment, not a semver.
    Entry(
        dir="middleware/segger_rtt", name="SEGGER RTT",
        originator="SEGGER Microcontroller GmbH",
        upstream="NOASSERTION",
        license_spdx="LicenseRef-segger-rtt-friendly", license_location="file",
        license_file="LICENSE.md",
        version=RegexRule(
            file="RTT/SEGGER_RTT.h",
            pattern=r"\$Rev:\s*(\d+)\s*\$",
            order=("1",),
            expect="Revision: $Rev: 25842 $ (SVN revision in header comment)",
        ),    ),
    # Same SEGGER friendly terms but carried inside the header itself; the
    # component ships no standalone LICENSE file.
    Entry(
        dir="middleware/segger_sysview", name="SEGGER SystemView",
        originator="SEGGER Microcontroller GmbH",
        upstream="NOASSERTION",
        license_spdx="LicenseRef-segger-sysview-friendly", license_location="header",
        license_file=None,
        version=RegexRule(
            file="SYSVIEW/SEGGER_SYSVIEW.h",
            pattern=r"\$Rev:\s*(\d+)\s*\$",
            order=("1",),
            expect="Revision: $Rev: 28768 $ (SVN revision in header comment)",
        ),    ),
    Entry(
        dir="middleware/tinycrypt", name="TinyCrypt", originator="Intel Corporation",
        upstream="https://github.com/intel/tinycrypt",
        license_spdx="BSD-3-Clause", license_location="file", license_file="LICENSE",
        version=VersionFileRule(style="plain"),
        purl="pkg:github/intel/tinycrypt@{v}",
    ),
    # VERSION + LICENSE.md + LICENSE.spdx triple: the most regular component
    # in the tree. Upstream URL stated in the component's own README.
    Entry(
        dir="middleware/trace_recorder", name="Trace Recorder", originator="Percepio AB",
        upstream="https://github.com/percepio/TraceRecorderSource",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE.md",
        version=VersionFileRule(style="plain"),
        purl="pkg:github/percepio/TraceRecorderSource@{v}",
    ),
    # Biggest license-evidence gap in the tree: copyright headers name
    # Fraunhofer IPMS but no LICENSE file and no license text exists anywhere
    # in the component; the curated SPDX value stays NOASSERTION until the
    # upstream license is verified (inventory flags this as top risk).
    Entry(
        dir="middleware/tsn", name="TSN stack (Fraunhofer IPMS)",
        originator="Fraunhofer Institute for Photonic Microsystems (IPMS)",
        upstream="NOASSERTION",
        license_spdx="NOASSERTION", license_location="header", license_file=None,
        version=VersionFileRule(style="plain"),
        notes="no LICENSE file and no license text in headers; only copyright "
              "notices; upstream license unverified (inventory top risk)",
    ),
    # vg_lite.h carries an MIT-style permission grant; the only version
    # indication is the VGLITE_VERSION_3_0 generation macro, so the curated
    # version is the major generation only.
    Entry(
        dir="middleware/vglite", name="VGLite", originator="Vivante Corporation",
        upstream="NOASSERTION",
        license_spdx="MIT", license_location="header", license_file=None,
        version=ManualVersion(
            version="3.0",
            reason="only VGLITE_VERSION_3_0 generation macro in vg_lite.h; "
                   "full 3.0.x has no in-tree source (inventory)",
        ),
    ),
    Entry(
        dir="middleware/rvbacktrace", name="rvbacktrace",
        originator="RT-Thread Development Team",
        upstream="NOASSERTION",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG.md",
            pattern=r"##\s*\[(\d+\.\d+\.\d+)\]",
            order=("1",),
            expect="## [1.0.1] - date",
        ),
    ),

    # -----------------------------------------------------------------------
    # Inventory table 1: nested third-party units.
    # -----------------------------------------------------------------------

    # CMSIS RTOS2 API headers: license and revision live in cmsis_os2.h
    # itself (SPDX Apache-2.0, $Revision header comment, no macro).
    Entry(
        dir="middleware/CMSIS/RTOS2", name="CMSIS-RTOS2 API", originator="Arm Limited",
        upstream="https://github.com/ARM-software/CMSIS_5",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=RegexRule(
            file="Include/cmsis_os2.h",
            pattern=r"\$Revision:\s*V(\d+\.\d+\.\d+)",
            order=("1",),
            expect="'$Revision: V2.2.0' header comment (file-level, not a macro)",
        ),
        purl="pkg:github/ARM-software/CMSIS_5@{v}",
    ),
    # Arm's CMSIS-RTOS2 wrapper for FreeRTOS (cmsis_os.h carries SPDX
    # Apache-2.0). The wrapper itself ships no version identifier.
    Entry(
        dir="middleware/CMSIS/RTOS2/FreeRTOS", name="CMSIS-RTOS2 FreeRTOS wrapper",
        originator="Arm Limited",
        upstream="https://github.com/ARM-software/CMSIS-FreeRTOS",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version identifier in the wrapper files (inventory)",
        ),
        parent="middleware/CMSIS/RTOS2",
    ),
    # Silicon Labs' CMSIS-RTOS2 wrapper for MicriumOS. Files are mixed-licensed
    # across three grants: cmsis_os2.c and rtos_utils_priv.h point at the
    # Silicon Labs MSLA, cmsis_os2.c additionally embeds an Arm Limited
    # Apache-2.0 block for the Arm-derived wrapper portion, and
    # sl_cmsis_os2_common.h declares SPDX Zlib. Upstream repo and the Gecko
    # SDK source version are stated in the component's own CHANGELOG (a real
    # in-tree version source the inventory's "no version macro" note missed).
    Entry(
        dir="middleware/CMSIS/RTOS2/MicriumOS", name="CMSIS-RTOS2 MicriumOS wrapper",
        originator="Silicon Labs",
        upstream="https://github.com/SiliconLabs/gecko_sdk",
        license_spdx="LicenseRef-silabs-msla AND Apache-2.0 AND Zlib",
        license_location="header",
        license_file=None,
        version=RegexRule(
            file="CHANGELOG",
            pattern=r"Gecko SDK\s+(\d+\.\d+\.\d+)",
            order=("1",),
            expect="'- Gecko SDK 4.4.0 : gsdk_4.4/...' line in CHANGELOG",
        ),
        purl="pkg:github/SiliconLabs/gecko_sdk@{v}",
        notes="MSLA in cmsis_os2.c/rtos_utils_priv.h; Arm Apache-2.0 block for "
              "the Arm-derived portion in cmsis_os2.c; Zlib in "
              "sl_cmsis_os2_common.h",
        parent="middleware/CMSIS/RTOS2",
    ),
    Entry(
        dir="middleware/CMSIS/RTOS2/RTThread", name="CMSIS-RTOS2 RT-Thread wrapper",
        originator="RT-Thread Development Team",
        upstream="NOASSERTION",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version identifier in the wrapper files (inventory)",
        ),
        parent="middleware/CMSIS/RTOS2",
    ),
    # ST's CMSIS-RTOS2 wrapper for ThreadX (cmsis_os2.c Copyright 2020 ST,
    # SPDX Apache-2.0; includes Arm-derived portions 2013-2019).
    Entry(
        dir="middleware/CMSIS/RTOS2/ThreadX", name="CMSIS-RTOS2 ThreadX wrapper",
        originator="STMicroelectronics",
        upstream="NOASSERTION",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version identifier in the wrapper files (inventory)",
        ),
        parent="middleware/CMSIS/RTOS2",
    ),
    # The five Azure RTOS components share one VERSION file at the parent
    # directory listing per-component versions (hence file="../VERSION").
    # filex is the only one at a different patch level.
    Entry(
        dir="middleware/eclipse_threadx/threadx", name="ThreadX",
        originator="Microsoft Corporation",
        upstream="https://github.com/eclipse-threadx/threadx",
        license_spdx="MIT", license_location="file", license_file="LICENSE.txt",
        version=VersionFileRule(style="named", name="threadx", file="../VERSION"),
        purl="pkg:github/eclipse-threadx/threadx@{v}",
    ),
    Entry(
        dir="middleware/eclipse_threadx/filex", name="FileX",
        originator="Microsoft Corporation",
        upstream="https://github.com/eclipse-threadx/filex",
        license_spdx="MIT", license_location="file", license_file="LICENSE.txt",
        version=VersionFileRule(style="named", name="filex", file="../VERSION"),
        purl="pkg:github/eclipse-threadx/filex@{v}",
    ),
    Entry(
        dir="middleware/eclipse_threadx/netxduo", name="NetX Duo",
        originator="Microsoft Corporation",
        upstream="https://github.com/eclipse-threadx/netxduo",
        license_spdx="MIT", license_location="file", license_file="LICENSE.txt",
        version=VersionFileRule(style="named", name="netxduo", file="../VERSION"),
        purl="pkg:github/eclipse-threadx/netxduo@{v}",
    ),
    Entry(
        dir="middleware/eclipse_threadx/usbx", name="USBX",
        originator="Microsoft Corporation",
        upstream="https://github.com/eclipse-threadx/usbx",
        license_spdx="MIT", license_location="file", license_file="LICENSE.txt",
        version=VersionFileRule(style="named", name="usbx", file="../VERSION"),
        purl="pkg:github/eclipse-threadx/usbx@{v}",
    ),
    # Source headers declare SPDX MIT while guix/guix/LICENSE.txt carries the
    # MS Azure RTOS distribution terms; the curated ruling is MIT, recorded in
    # notes (license_location=override, see closure audit). The in-tree README
    # points at the archived azure-rtos org; the live canonical repo is used.
    Entry(
        dir="middleware/eclipse_threadx/guix", name="Azure RTOS GUIX",
        originator="Microsoft Corporation",
        upstream="https://github.com/eclipse-threadx/guix",
        license_spdx="MIT", license_location="override", license_file=None,
        version=VersionFileRule(style="named", name="guix", file="../VERSION"),
        purl="pkg:github/eclipse-threadx/guix@{v}",
        notes=("source headers declare SPDX MIT; guix/guix/LICENSE.txt carries "
               "MS Azure RTOS distribution terms; curated ruling: MIT "
               "(see closure audit)"),
    ),
    # erpc and rpmsg_lite share one CHANGELOG at the erpc parent (file stays
    # "../CHANGELOG" for both); the LICENSE files are per-component.
    Entry(
        dir="middleware/erpc/erpc", name="eRPC",
        originator="Freescale Semiconductor AND NXP",
        upstream="https://github.com/EmbeddedRPC/erpc",
        license_spdx="BSD-3-Clause", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="../CHANGELOG",
            pattern=r"-\s*v(\d+\.\d+\.\d+)",
            order=("1",),
            expect="## Version block: '- v1.10.0' at the top of the shared "
                   "erpc CHANGELOG",
        ),
        purl="pkg:github/EmbeddedRPC/erpc@{v}",
    ),
    # The rpmsg_lite LICENSE carries four holders' terms: NXP, Freescale
    # (2014-2016), Mentor Graphics, and Xilinx for their contributed files.
    Entry(
        dir="middleware/erpc/rpmsg_lite", name="RPMsg-Lite",
        originator=("NXP Semiconductors AND Freescale Semiconductor AND "
                    "Mentor Graphics AND Xilinx"),
        upstream="https://github.com/NXPmicro/rpmsg-lite",
        license_spdx="BSD-3-Clause", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="../CHANGELOG",
            pattern=r"-\s*v(\d+\.\d+\.\d+)",
            order=("1",),
            expect="## Version block: '- v1.10.0' at the top of the shared "
                   "erpc CHANGELOG (does not distinguish sub-components)",
        ),
        purl="pkg:github/NXPmicro/rpmsg-lite@{v}",
    ),
    # ptpd v1/v2 are two releases of one upstream repo; the v1 version is the
    # RELEASE_NOTES heading. COPYRIGHT is an ISC-style permission grant.
    Entry(
        dir="middleware/ptpd/v1", name="ptpd v1",
        originator="Kendall Correll AND Aidan Williams AND Jan Breuer",
        upstream="https://github.com/ptpd/ptpd",
        license_spdx="ISC", license_location="file", license_file="COPYRIGHT",
        version=RegexRule(
            file="RELEASE_NOTES",
            pattern=r"\nv(\d+\.\d+\.\d+),\s",
            order=("1",),
            expect="'v1.0.0, 9 August 2008:' release heading",
        ),
        purl="pkg:github/ptpd/ptpd@{v}",
    ),
    # v2 never had a tagged release after v2rc1 (January 2010); the notes
    # stop there and the sources carry no version macro, so the version is
    # curated.
    Entry(
        dir="middleware/ptpd/v2", name="ptpd v2",
        originator=("Kendall Correll AND Aidan Williams AND Gael Mace AND "
                    "Alexandre Van Kempen AND Jan Breuer"),
        upstream="https://github.com/ptpd/ptpd",
        license_spdx="ISC", license_location="file", license_file="COPYRIGHT",
        version=ManualVersion(
            version="v2rc1",
            reason="RELEASE_NOTES stops at v2rc1 (January 2010); no version "
                   "macro in sources",
        ),        purl="pkg:github/ptpd/ptpd@{v}",
    ),
    # Commit-hash versioning; PORTING_NOTES.md records the local patch set
    # (see modified field).
    Entry(
        dir="middleware/tflm", name="TensorFlow Lite Micro", originator="Google",
        upstream="https://github.com/tensorflow/tflite-micro",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG",
            pattern=r"Commit\s*:\s*([0-9a-f]{40})",
            order=("1",),
            expect="'Commit :<40-hex>' under the '## Version' heading",
        ),
        modified="vendored with HPMicro porting changes (__HPMICRO__, see PORTING_NOTES)",
        purl="pkg:github/tensorflow/tflite-micro@{v}",
    ),
    # Vendored library subsets inside tflm: no version source of their own;
    # they ride the tflm baseline (parent=middleware/tflm).
    Entry(
        dir="middleware/tflm/third_party/gemmlowp", name="gemmlowp",
        originator="Google",
        upstream="https://github.com/google/gemmlowp",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version source in the vendored subset (inventory)",
        ),
        parent="middleware/tflm",
    ),
    Entry(
        dir="middleware/tflm/third_party/kissfft", name="kissfft",
        originator="Mark Borgerding",
        upstream="https://github.com/mborgerding/kissfft",
        license_spdx="BSD-3-Clause", license_location="file", license_file="COPYING",
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version source in the vendored subset (inventory)",
        ),
        parent="middleware/tflm",
    ),
    # ruy ships only its header subset here; the Apache-2.0 grant lives in
    # the source headers (no LICENSE file in the subset).
    Entry(
        dir="middleware/tflm/third_party/ruy", name="ruy", originator="Google LLC",
        upstream="https://github.com/google/ruy",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version source in the vendored subset (inventory)",
        ),
        parent="middleware/tflm",
    ),
    # flatbuffers is vendored as an include/ headers subset only, not a full
    # distribution; the Apache-2.0 grant lives in the headers.
    Entry(
        dir="middleware/tflm/third_party/flatbuffers", name="flatbuffers (headers)",
        originator="Google Inc.",
        upstream="https://github.com/google/flatbuffers",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version source in the vendored subset (inventory)",
        ),
        parent="middleware/tflm",
    ),
    # The uC-OS3/uC-CPU/uC-LIB triple shares one curated VERSION file at the
    # ucos_iii parent ("uC-OS3:V3.08.02" style lines, hence file="../VERSION"
    # and strip="V"). Weston Embedded relicensed the Micrium sources under
    # Apache-2.0.
    Entry(
        dir="middleware/ucos_iii/uC-OS3", name="uC-OS3",
        originator="Weston Embedded",
        upstream="https://github.com/weston-embedded/uC-OS3",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=VersionFileRule(style="named", name="uC-OS3", strip="V", file="../VERSION"),
        purl="pkg:github/weston-embedded/uC-OS3@{v}",
    ),
    Entry(
        dir="middleware/ucos_iii/uC-CPU", name="uC-CPU",
        originator="Weston Embedded",
        upstream="https://github.com/weston-embedded/uC-CPU",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=VersionFileRule(style="named", name="uC-CPU", strip="V", file="../VERSION"),
        purl="pkg:github/weston-embedded/uC-CPU@{v}",
    ),
    Entry(
        dir="middleware/ucos_iii/uC-LIB", name="uC-LIB",
        originator="Weston Embedded",
        upstream="https://github.com/weston-embedded/uC-LIB",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=VersionFileRule(style="named", name="uC-LIB", strip="V", file="../VERSION"),
        purl="pkg:github/weston-embedded/uC-LIB@{v}",
    ),

    # -----------------------------------------------------------------------
    # Inventory table 3 (mixed upstream core + HPMicro port), expanded per
    # closure-audit section 3: the upstream core registers, the port does not.
    # -----------------------------------------------------------------------

    # Two-segment upstream versioning (no patch field). The two defines carry
    # interleaved doc comments, so the groups use a lazy gap (same as lwip).
    Entry(
        dir="middleware/CANopenNode", name="CANopenNode",
        originator="Janez Paternoster",
        upstream="https://github.com/CANopenNode/CANopenNode",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="301/CO_driver.h",
            pattern=(r"#define\s+CO_VERSION_MAJOR\s+(\d+)"
                     r"[\s\S]*?#define\s+CO_VERSION_MINOR\s+(\d+)"),
            order=("1", "2"),
            expect="#define CO_VERSION_MAJOR 4 / CO_VERSION_MINOR 0 "
                   "(no patch field)",
        ),
        purl="pkg:github/CANopenNode/CANopenNode@{v}",
    ),
    Entry(
        dir="middleware/cherrysh", name="cherrysh", originator="Egahp",
        upstream="https://github.com/cherry-embedded/CherrySH",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG.md",
            pattern=r"##\s*\[(\d+\.\d+\.\d+)\]",
            order=("1",),
            expect="## [1.0.0] - date",
        ),
    ),
    # Nested readline library with its own LICENSE and CHANGELOG (independent
    # registration identity per closure audit), but no standalone repo: it
    # lives as a subdirectory of the CherrySH repository.
    Entry(
        dir="middleware/cherrysh/CherryRL", name="CherryRL", originator="Egahp",
        upstream="https://github.com/cherry-embedded/CherrySH",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG.md",
            pattern=r"##\s*\[(\d+\.\d+\.\d+)\]",
            order=("1",),
            expect="## [1.0.0] - date",
        ),
        notes="CherryRL lives as a subdirectory of the CherrySH repository, "
              "no standalone repo exists",
        parent="middleware/cherrysh",
    ),
    # Upstream URL stated in the component's own README line 15. No version
    # source exists anywhere in the component (inventory tier C).
    Entry(
        dir="middleware/esp_hosted_mcu", name="esp-hosted-mcu",
        originator="Espressif Systems",
        upstream="https://github.com/espressif/esp-hosted-mcu",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=ManualVersion(
            version="NOASSERTION",
            reason="no VERSION file, no version macro, README carries no "
                   "component version (inventory)",
        ),
    ),
    # protobuf-c vendored inside esp_hosted_mcu with its own LICENSE and
    # ChangeLog (independent upstream identity per closure audit).
    Entry(
        dir="middleware/esp_hosted_mcu/common/protobuf-c", name="protobuf-c",
        originator="Dave Benson and the protobuf-c authors",
        upstream="https://github.com/protobuf-c/protobuf-c",
        license_spdx="BSD-2-Clause", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="ChangeLog",
            pattern=r"^protobuf-c \((\d+\.\d+\.\d+)\)",
            order=("1",),
            expect="'protobuf-c (1.4.1)' heading at the top of the ChangeLog",
        ),
        purl="pkg:github/protobuf-c/protobuf-c@{v}",
        parent="middleware/esp_hosted_mcu",
    ),
    # The registered unit is the whole middleware/lvgl dir: the upstream repo
    # snapshot sits two levels deep (lvgl/lvgl/), so both the version macro
    # and the LICENCE.txt are reached through that nested path. porting/ is
    # the HPMicro port and stays inside the same unit per closure audit.
    Entry(
        dir="middleware/lvgl", name="LVGL", originator="LVGL Kft",
        upstream="https://github.com/lvgl/lvgl",
        license_spdx="MIT", license_location="file", license_file="lvgl/LICENCE.txt",
        version=RegexRule(
            file="lvgl/lv_version.h",
            pattern=(r"#define\s+LVGL_VERSION_MAJOR\s+(\d+)"
                     r"[\s\S]*?#define\s+LVGL_VERSION_MINOR\s+(\d+)"
                     r"[\s\S]*?#define\s+LVGL_VERSION_PATCH\s+(\d+)"),
            order=("1", "2", "3"),
            expect="#define LVGL_VERSION_MAJOR 9 / MINOR 5 / PATCH 0 "
                   "(macro sits two dirs deep inside the snapshot)",
        ),        purl="pkg:github/lvgl/lvgl@{v}",
    ),
    # libmicroros is vendored as prebuilt .a bundles (multiple ABI variants,
    # same source); the version is the ROS 2 release codename at the top of
    # CHANGELOG.rst, not a semver. The tree states no holder or repo URL.
    Entry(
        dir="middleware/microros", name="micro-ROS (libmicroros)",
        originator="NOASSERTION",
        upstream="NOASSERTION",
        license_spdx="Apache-2.0", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="CHANGELOG.rst",
            pattern=r"([a-z]+)\s+\(\d{4}-\d{2}-\d{2}\)",
            order=("1",),
            expect="'kilted (2026-01-01)' release heading (ROS 2 codename)",
        ),
        notes=("prebuilt kilted .a bundles (ilp32 variants) plus driver; "
               "LICENSE is plain Apache-2.0 text with no holder line, and no "
               "upstream URL is stated in tree"),
    ),
    # Amazon's POSIX layer for FreeRTOS, nested inside microros; MIT grant in
    # every header. No version identifier in the vendored copy (inventory
    # tier C ruling from the closure audit).
    Entry(
        dir="middleware/microros/lib/FreeRTOS-Plus-POSIX", name="FreeRTOS-Plus-POSIX",
        originator="Amazon.com, Inc. or its affiliates",
        upstream="https://github.com/FreeRTOS/Lab-Project-FreeRTOS-POSIX",
        license_spdx="MIT", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version identifier in the vendored copy (closure "
                   "audit section 4.3)",
        ),
        parent="middleware/microros",
    ),
    # Renamed fork: upstream is Bellard's quickjs (non-GitHub site, so no
    # purl); the SDK copy renames quickjs_* to mquickjs_*. The Changelog is
    # date-headed, so the version is the first-public-release date.
    Entry(
        dir="middleware/mquickjs", name="mquickjs",
        originator="Fabrice Bellard AND Charlie Gordon",
        upstream="https://bellard.org/quickjs/",
        license_spdx="MIT", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="Changelog",
            pattern=r"^(\d{4}-\d{2}-\d{2}):",
            order=("1",),
            expect="'2025-12-22: First public version' first Changelog line",
        ),
        modified="renamed fork of quickjs (quickjs_* -> mquickjs_*)",
    ),
    # Commit-hash version in the VERSION file. include/arm_nnfunctions_modified.h
    # is an Arm CMSIS-NN derived single file: per closure audit it merges into
    # this host entry with a note instead of a separate unit.
    Entry(
        dir="middleware/tinyengine", name="TinyEngine", originator="MIT HAN Lab",
        upstream="https://github.com/mit-han-lab/tinyengine",
        license_spdx="MIT", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="VERSION",
            pattern=r"version\s+([0-9a-f]{40})",
            order=("1",),
            expect="'- version <40-hex>' under the '# Time 2024.01.03' line",
        ),
        purl="pkg:github/mit-han-lab/tinyengine@{v}",
        notes="include/arm_nnfunctions_modified.h is Arm CMSIS-NN derived "
              "(merged into this entry per closure audit)",
    ),
    Entry(
        dir="middleware/tinyusb", name="TinyUSB", originator="hathach (tinyusb.org)",
        upstream="https://github.com/hathach/tinyusb",
        license_spdx="MIT", license_location="file", license_file="LICENSE",
        version=RegexRule(
            file="src/tusb_option.h",
            pattern=(r"#define\s+TUSB_VERSION_MAJOR\s+(\d+)"
                     r"[\s\S]*?#define\s+TUSB_VERSION_MINOR\s+(\d+)"
                     r"[\s\S]*?#define\s+TUSB_VERSION_REVISION\s+(\d+)"),
            order=("1", "2", "3"),
            expect="#define TUSB_VERSION_MAJOR 0 / MINOR 20 / REVISION 0",
        ),        purl="pkg:github/hathach/tinyusb@{v}",
    ),
    # Header-only CLI library nested inside tinyusb with its own upstream
    # identity; MIT grant inside the single header, no version identifier.
    Entry(
        dir="middleware/tinyusb/lib/embedded-cli", name="embedded-cli",
        originator="Sviatoslav Kokurin (funbiscuit)",
        upstream="https://github.com/funbiscuit/embedded-cli",
        license_spdx="MIT", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="header-only library carries no version identifier",
        ),
        parent="middleware/tinyusb",
    ),
    # Tier C (manual). Ampak ships a CHANGELOG only; no public upstream repo,
    # so upstream stays NOASSERTION (fabricating a URL is forbidden).
    Entry(
        dir="middleware/wifi", name="Ampak mhd_wifi", originator="Ampak",
        upstream="NOASSERTION",
        license_spdx="BSD-3-Clause", license_location="file",
        license_file="mhd_wifi/LICENSE.txt",
        version=ManualVersion(
            version="1.0.11 B006",
            reason="Ampak ships CHANGELOG only, no upstream repo",
        ),
    ),
    # Third-party code inside the otherwise first-party hpm_math tree: the
    # headers are Arm CMSIS-DSP derived (SPDX Apache-2.0 in each riscv_dsp_*.h)
    # with Andes prebuilt .a libraries. The only version identifier is the
    # toolchain build tag in the CHANGELOG.
    Entry(
        dir="middleware/hpm_math/nds_dsp", name="Andes DSP library (nds_dsp)",
        originator="Arm Limited AND Andes Technology Corporation",
        upstream="NOASSERTION",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="2023-01-06_nds32le-elf-newlib-v5x-62c1f3633",
            reason="only version identifier is the toolchain build tag in the "
                   "CHANGELOG; no upstream release version",
        ),
        notes="headers are Arm CMSIS-DSP derived; Andes supplies the "
              "prebuilt .a libraries (merged into one entry per closure audit)",
    ),
    Entry(
        dir="middleware/hpm_math/nds_nn", name="Andes NN library (nds_nn)",
        originator="Arm Limited AND Andes Technology Corporation",
        upstream="NOASSERTION",
        license_spdx="Apache-2.0", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="no version source (inventory)",
        ),
        notes="headers are Andes CMSIS-NN style derived; Andes supplies the "
              "prebuilt .a libraries",
    ),
    # NXP SDK-derived codec drivers (Freescale/NXP copyright headers, SPDX
    # BSD-3-Clause); no standalone public repo is asserted for them.
    Entry(
        dir="components/codec/sgtl5000", name="SGTL5000 codec driver",
        originator="Freescale Semiconductor AND NXP",
        upstream="NOASSERTION",
        license_spdx="BSD-3-Clause", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="NXP SDK-derived driver carries no version macro (inventory)",
        ),
        notes="NXP SDK derived (Freescale 2015 / NXP 2016-2019 headers) with "
              "HPMicro adaptations",
    ),
    Entry(
        dir="components/codec/wm8960", name="WM8960 codec driver",
        originator="Freescale Semiconductor AND NXP",
        upstream="NOASSERTION",
        license_spdx="BSD-3-Clause", license_location="header", license_file=None,
        version=ManualVersion(
            version="NOASSERTION",
            reason="NXP SDK-derived driver carries no version macro (inventory)",
        ),
        notes="NXP SDK derived (Freescale 2015 / NXP 2016-2021 headers) with "
              "HPMicro adaptations",
    ),
)

# Deliberately unregistered directories: (dir, evidence reason). A row here
# tells the audit that a directory was reviewed and excluded on evidence,
# as opposed to not yet reviewed. Parent dirs whose registration units are
# all nested children (e.g. middleware/erpc) are covered by their children
# and are not listed separately.
SKIPPED: Tuple[Tuple[str, str], ...] = (
    ("middleware/hpm_math",
     "HPMicro-authored (hpm_math.h, 2022-2026, BSD-3-Clause); nested nds_dsp/ "
     "and nds_nn/ are third-party and registered separately (inventory table 3)"),
    ("middleware/hpm_math/sw_dsp",
     "HPMicro-authored (2022-2026, BSD-3-Clause), no third-party code"),
    ("middleware/audio_codec",
     "HPMicro-authored: sole copyright holder 'Copyright (c) 2022 HPMicro' + "
     "SPDX BSD-3-Clause across hpm_audio_codec.h and all wav/hpm_decoder/ "
     "sources (inventory table 2)"),
    ("middleware/hpm_mcl",
     "HPMicro-authored: hpm_block.h HPMicro (2021-2022) + SPDX BSD-3-Clause "
     "(inventory table 2)"),
    ("middleware/hpm_mcl_v2",
     "HPMicro-authored: hpm_mcl_physical.h HPMicro (2023) + SPDX BSD-3-Clause "
     "(inventory table 2)"),
    ("middleware/hpm_audio_core",
     "HPMicro-authored: sources and headers under src carry HPMicro (2026) and SPDX BSD-3-Clause"),
    ("middleware/hpm_sdmmc",
     "HPMicro-authored: lib/hpm_sdmmc_common.c HPMicro (2021-2025) + SPDX "
     "BSD-3-Clause; lib/ and port/ verified all-HPMicro despite the missing "
     "hpm_ name prefix (inventory table 2)"),
    ("components/codec",
     "HPMicro-authored except codec/sgtl5000 and codec/wm8960, which derive "
     "from NXP drivers and are registered separately (inventory tables 2-3); "
     "e.g. codec/es8389 and codec/wm8978 carry only HPMicro headers"),
    ("components/adc",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/adc_v2",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/camera",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/debug_console",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/dma_mgr",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/eeprom_emulation",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/eeprom_hal",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/enet_phy",
     "HPMicro-authored rewrites: all vendor PHY drivers (dp83848/dp83867/"
     "rtl8201/rtl8211/rtl8211f/lan8720/jl1111) carry no vendor copyright "
     "header (inventory table 2)"),
    ("components/i2c",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/i2s_over_spi",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/ipc_event_mgr",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/jpeg",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/log",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/panel",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/plb",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/pmbus",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/ppi",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/sccb",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/segment_led",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/serial_nor",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/smbus",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/spi",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/touch",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/tsw_phy",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/uart_lin",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
    ("components/usb",
     "HPMicro-authored: copyright headers verified HPMicro-only (inventory "
     "table 2, components/ row)"),
)


def validate() -> "list[str]":
    """Return load-time schema violations, one message per problem."""
    errs = []
    ids = set()
    for e in ENTRIES:
        if e.license_location == "file" and not e.license_file:
            errs.append(f"{e.dir}: license_location=file requires license_file")
        if e.license_location == "override" and not e.notes:
            errs.append(f"{e.dir}: license_location=override requires notes")
        if e.license_location in ("header", "override") and e.license_file:
            errs.append(f"{e.dir}: license_file only valid for location=file")
        if e.license_location not in ("file", "header", "override"):
            errs.append(f"{e.dir}: unknown license_location {e.license_location!r}")
        if not isinstance(e.version, (RegexRule, VersionFileRule, ManualVersion)):
            errs.append(f"{e.dir}: unknown version rule type {type(e.version).__name__}")
        if e.upstream != "NOASSERTION" and not e.upstream.startswith("https://"):
            errs.append(f"{e.dir}: upstream must be https URL or NOASSERTION")
        if e.dir in ids:
            errs.append(f"{e.dir}: duplicate entry dir")
        ids.add(e.dir)
    return errs
