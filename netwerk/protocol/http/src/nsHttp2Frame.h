/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* ***** BEGIN LICENSE BLOCK *****
 * Version: MPL 1.1/GPL 2.0/LGPL 2.1
 *
 * The contents of this file are subject to the Mozilla Public License Version
 * 1.1 (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 * http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTY OF ANY KIND, either express or implied. See the License
 * for the specific language governing rights and limitations under the
 * License.
 *
 * The Original Code is RetroZilla.
 *
 * The Initial Developer of the Original Code is
 * RetroZilla Contributors.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef nsHttp2Frame_h__
#define nsHttp2Frame_h__

#include "nscore.h"
#include "nsString.h"

#define NS_HTTP2_CONNECTION_PREFACE "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n"
#define NS_HTTP2_CONNECTION_PREFACE_LEN 24
#define NS_HTTP2_FRAME_HEADER_SIZE 9
#define NS_HTTP2_DEFAULT_MAX_FRAME_SIZE 16384
#define NS_HTTP2_MAX_ALLOWED_FRAME_SIZE 16777215
#define NS_HTTP2_DEFAULT_WINDOW_SIZE 65535
#define NS_HTTP2_MAX_HEADER_BLOCK_SIZE 65536
#define NS_HTTP2_MAX_CONTINUATION_FRAMES 64

enum nsHttp2FrameType {
  NS_HTTP2_FRAME_DATA          = 0x0,
  NS_HTTP2_FRAME_HEADERS       = 0x1,
  NS_HTTP2_FRAME_PRIORITY      = 0x2,
  NS_HTTP2_FRAME_RST_STREAM    = 0x3,
  NS_HTTP2_FRAME_SETTINGS      = 0x4,
  NS_HTTP2_FRAME_PUSH_PROMISE  = 0x5,
  NS_HTTP2_FRAME_PING          = 0x6,
  NS_HTTP2_FRAME_GOAWAY        = 0x7,
  NS_HTTP2_FRAME_WINDOW_UPDATE = 0x8,
  NS_HTTP2_FRAME_CONTINUATION  = 0x9
};

enum nsHttp2FrameFlags {
  NS_HTTP2_FLAG_NONE        = 0x00,
  NS_HTTP2_FLAG_END_STREAM  = 0x01,
  NS_HTTP2_FLAG_ACK         = 0x01,
  NS_HTTP2_FLAG_END_HEADERS = 0x04,
  NS_HTTP2_FLAG_PADDED      = 0x08,
  NS_HTTP2_FLAG_PRIORITY    = 0x20
};

enum nsHttp2ErrorCode {
  NS_HTTP2_NO_ERROR            = 0x0,
  NS_HTTP2_PROTOCOL_ERROR      = 0x1,
  NS_HTTP2_INTERNAL_ERROR      = 0x2,
  NS_HTTP2_FLOW_CONTROL_ERROR  = 0x3,
  NS_HTTP2_SETTINGS_TIMEOUT    = 0x4,
  NS_HTTP2_STREAM_CLOSED       = 0x5,
  NS_HTTP2_FRAME_SIZE_ERROR    = 0x6,
  NS_HTTP2_REFUSED_STREAM      = 0x7,
  NS_HTTP2_CANCEL              = 0x8,
  NS_HTTP2_COMPRESSION_ERROR   = 0x9,
  NS_HTTP2_CONNECT_ERROR       = 0xa,
  NS_HTTP2_ENHANCE_YOUR_CALM   = 0xb,
  NS_HTTP2_INADEQUATE_SECURITY = 0xc
};

enum nsHttp2SettingsId {
  NS_HTTP2_SETTINGS_HEADER_TABLE_SIZE      = 0x1,
  NS_HTTP2_SETTINGS_ENABLE_PUSH            = 0x2,
  NS_HTTP2_SETTINGS_MAX_CONCURRENT_STREAMS = 0x3,
  NS_HTTP2_SETTINGS_INITIAL_WINDOW_SIZE    = 0x4,
  NS_HTTP2_SETTINGS_MAX_FRAME_SIZE         = 0x5,
  NS_HTTP2_SETTINGS_MAX_HEADER_LIST_SIZE   = 0x6
};

struct nsHttp2Setting
{
  PRUint16 id;
  PRUint32 value;
};

struct nsHttp2FrameHeader
{
  PRUint32 length;
  PRUint8  type;
  PRUint8  flags;
  PRUint32 streamId;
};

// Incremental RFC 9113 9-byte binary frame parser.
class nsHttp2FrameParser
{
public:
  nsHttp2FrameParser();
  ~nsHttp2FrameParser();

  void SetMaxFrameSize(PRUint32 maxSize) { mMaxFrameSize = maxSize; }
  PRUint32 MaxFrameSize() const { return mMaxFrameSize; }

  // Feed incoming socket bytes. Returns NS_OK (check IsComplete()), or an
  // error code if a frame violates size or padding rules.
  nsresult Feed(const char *data, PRUint32 len, PRUint32 *consumed);

  PRBool IsComplete() const { return mComplete; }
  const nsHttp2FrameHeader &Header() const { return mHeader; }

  // Effective payload pointer and length (with PADDED and PRIORITY stripped).
  const PRUint8 *Payload() const;
  PRUint32 PayloadLength() const;

  // Raw payload (before stripping) for frame types that need exact length.
  PRUint32 RawPayloadLength() const { return mHeader.length; }

  void Reset();

private:
  nsresult UnpackEffectivePayload();

  PRUint8            mHeaderBuf[NS_HTTP2_FRAME_HEADER_SIZE];
  PRUint32           mHeaderBytes;
  nsHttp2FrameHeader mHeader;
  nsCString          mPayloadBuf;
  PRUint32           mEffectiveOffset;
  PRUint32           mEffectiveLength;
  PRUint32           mMaxFrameSize;
  PRBool             mComplete;
};

// RFC 9113 frame serializer and control-frame payload decoders.
class nsHttp2Frame
{
public:
  static void WriteHeader(nsCString &out, PRUint32 length,
                          PRUint8 type, PRUint8 flags, PRUint32 streamId);

  static void WriteSettings(nsCString &out, const nsHttp2Setting *settings,
                            PRUint32 count, PRBool ack);

  static void WriteWindowUpdate(nsCString &out, PRUint32 streamId,
                                PRUint32 increment);

  static void WritePing(nsCString &out, const PRUint8 opaque[8], PRBool ack);

  static void WriteRstStream(nsCString &out, PRUint32 streamId,
                             PRUint32 errorCode);

  static void WriteGoAway(nsCString &out, PRUint32 lastStreamId,
                          PRUint32 errorCode);

  static void WriteData(nsCString &out, PRUint32 streamId,
                        const char *data, PRUint32 len, PRBool endStream);

  static void WriteHeaders(nsCString &out, PRUint32 streamId,
                           const char *headerBlock, PRUint32 len,
                           PRBool endStream, PRUint32 maxFrameSize);

  static PRBool ParseSettings(const PRUint8 *payload, PRUint32 len,
                              nsHttp2Setting *outSettings, PRUint32 maxOut,
                              PRUint32 *outCount);

  static PRBool ParseWindowUpdate(const PRUint8 *payload, PRUint32 len,
                                  PRUint32 *outIncrement);

  static PRBool ParseRstStream(const PRUint8 *payload, PRUint32 len,
                               PRUint32 *outErrorCode);

  static PRBool ParseGoAway(const PRUint8 *payload, PRUint32 len,
                            PRUint32 *outLastStreamId, PRUint32 *outErrorCode);

  static PRUint32 ReadUint32(const PRUint8 *p);
  static PRUint16 ReadUint16(const PRUint8 *p);
  static void AppendUint32(nsCString &out, PRUint32 val);
  static void AppendUint16(nsCString &out, PRUint16 val);
};

#endif // nsHttp2Frame_h__
