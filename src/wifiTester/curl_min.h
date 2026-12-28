#pragma once
/* The few pieces of libcurl the speed test uses. The toolchain has no curl
 * headers; the library is RedOnion's .tmp_update/lib/libcurl.so.4, opened only
 * when a test starts. The numbers are part of libcurl's fixed interface:
 * test_wifi_tester compares them with curl's own header when it is there. */
typedef void WT_CURL;
typedef long long wt_curl_off_t;
enum {
  WT_OPT_WRITEDATA = 10001,
  WT_OPT_URL = 10002,
  WT_OPT_RANGE = 10007,
  WT_OPT_ERRORBUFFER = 10010,
  WT_OPT_XFERINFODATA = 10057,
  WT_OPT_INTERFACE = 10062,
  WT_OPT_WRITEFUNCTION = 20011,
  WT_OPT_XFERINFOFUNCTION = 20219,
  WT_OPT_TIMEOUT = 13,
  WT_OPT_NOPROGRESS = 43,
  WT_OPT_FAILONERROR = 45,
  WT_OPT_FOLLOWLOCATION = 52,
  WT_OPT_SSL_VERIFYPEER = 64,
  WT_OPT_CONNECTTIMEOUT = 78,
  WT_OPT_SSL_VERIFYHOST = 81,
  WT_OPT_NOSIGNAL = 99,
  WT_OPT_IPRESOLVE = 113,
  WT_INFO_RESPONSE_CODE = 0x200002,
  WT_INFO_CONTENT_TYPE = 0x100012,
  WT_IPRESOLVE_V4 = 1,
  WT_ERROR_SIZE = 256,
  WT_E_OK = 0,
  WT_E_WRITE_ERROR = 23,
  WT_E_OPERATION_TIMEDOUT = 28
};
