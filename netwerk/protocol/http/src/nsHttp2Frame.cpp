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

#include "nsHttp2Frame.h"
#include "nsNetError.h"
#include <string.h>

nsHttp2FrameParser::nsHttp2FrameParser()
  : mHeaderBytes(0)
  , mEffectiveOffset(0)
  , mEffectiveLength(0)
  , mMaxFrameSize(NS_HTTP2_DEFAULT_MAX_FRAME_SIZE)
  , mComplete(PR_FALSE)
{
  memset(mHeaderBuf, 0, sizeof(mHeaderBuf));
  memset(&mHeader, 0, sizeof(mHeader));
}

nsHttp2FrameParser::~nsHttp2FrameParser()
{
}

void
nsHttp2FrameParser::Reset()
{
  mHeaderBytes = 0;
  mEffectiveOffset = 0;
  mEffectiveLength = 0;
  mComplete = PR_FALSE;
  mPayloadBuf.Truncate();
  memset(&mHeader, 0, sizeof(mHeader));
}

const PRUint8 *
nsHttp2FrameParser::Payload() const
{
  if (mEffectiveLength == 0 || mPayloadBuf.Length() < mEffectiveOffset + mEffectiveLength) {
    return nsnull;
  }
  return NS_REINTERPRET_CAST(const PRUint8 *, mPayloadBuf.get()) + mEffectiveOffset;
}

PRUint32
nsHttp2FrameParser::PayloadLength() const
{
  return mEffectiveLength;
}

nsresult
nsHttp2FrameParser::Feed(const char *data, PRUint32 len, PRUint32 *consumed)
{
  *consumed = 0;
  if (mComplete || !data || len == 0) {
    return NS_OK;
  }

  PRUint32 pos = 0;

  if (mHeaderBytes < NS_HTTP2_FRAME_HEADER_SIZE) {
    PRUint32 need = NS_HTTP2_FRAME_HEADER_SIZE - mHeaderBytes;
    PRUint32 take = (len < need) ? len : need;
    memcpy(mHeaderBuf + mHeaderBytes, data, take);
    mHeaderBytes += take;
    pos += take;

    if (mHeaderBytes < NS_HTTP2_FRAME_HEADER_SIZE) {
      *consumed = pos;
      return NS_OK;
    }

    mHeader.length = (PRUint32(mHeaderBuf[0]) << 16) |
                     (PRUint32(mHeaderBuf[1]) << 8) |
                     PRUint32(mHeaderBuf[2]);
    mHeader.type = mHeaderBuf[3];
    mHeader.flags = mHeaderBuf[4];
    mHeader.streamId = (PRUint32(mHeaderBuf[5] & 0x7f) << 24) |
                       (PRUint32(mHeaderBuf[6]) << 16) |
                       (PRUint32(mHeaderBuf[7]) << 8) |
                       PRUint32(mHeaderBuf[8]);

    if (mHeader.length > mMaxFrameSize) {
      *consumed = pos;
      return NS_ERROR_NET_RESET;
    }

    mPayloadBuf.Truncate();
    if (mHeader.length == 0) {
      mComplete = PR_TRUE;
      *consumed = pos;
      return UnpackEffectivePayload();
    }
  }

  if (mPayloadBuf.Length() < mHeader.length && pos < len) {
    PRUint32 need = mHeader.length - mPayloadBuf.Length();
    PRUint32 avail = len - pos;
    PRUint32 take = (avail < need) ? avail : need;
    mPayloadBuf.Append(data + pos, take);
    pos += take;
  }

  *consumed = pos;

  if (mPayloadBuf.Length() == mHeader.length) {
    mComplete = PR_TRUE;
    return UnpackEffectivePayload();
  }

  return NS_OK;
}

nsresult
nsHttp2FrameParser::UnpackEffectivePayload()
{
  PRUint32 offset = 0;
  PRUint32 total = mPayloadBuf.Length();
  const PRUint8 *raw = NS_REINTERPRET_CAST(const PRUint8 *, mPayloadBuf.get());
  PRUint32 padLen = 0;

  if ((mHeader.type == NS_HTTP2_FRAME_DATA ||
       mHeader.type == NS_HTTP2_FRAME_HEADERS ||
       mHeader.type == NS_HTTP2_FRAME_PUSH_PROMISE) &&
      (mHeader.flags & NS_HTTP2_FLAG_PADDED)) {
    if (total < 1) {
      return NS_ERROR_NET_RESET;
    }
    padLen = raw[0];
    offset += 1;
  }

  if (mHeader.type == NS_HTTP2_FRAME_HEADERS &&
      (mHeader.flags & NS_HTTP2_FLAG_PRIORITY)) {
    if (total < offset + 5) {
      return NS_ERROR_NET_RESET;
    }
    offset += 5;
  }

  if (offset + padLen > total) {
    return NS_ERROR_NET_RESET;
  }

  mEffectiveOffset = offset;
  mEffectiveLength = total - offset - padLen;
  return NS_OK;
}

//-----------------------------------------------------------------------------
// nsHttp2Frame serializers & decoders
//-----------------------------------------------------------------------------

PRUint32
nsHttp2Frame::ReadUint32(const PRUint8 *p)
{
  return (PRUint32(p[0]) << 24) |
         (PRUint32(p[1]) << 16) |
         (PRUint32(p[2]) << 8) |
         PRUint32(p[3]);
}

PRUint16
nsHttp2Frame::ReadUint16(const PRUint8 *p)
{
  return PRUint16((PRUint16(p[0]) << 8) | PRUint16(p[1]));
}

void
nsHttp2Frame::AppendUint32(nsCString &out, PRUint32 val)
{
  char b[4];
  b[0] = char((val >> 24) & 0xff);
  b[1] = char((val >> 16) & 0xff);
  b[2] = char((val >> 8) & 0xff);
  b[3] = char(val & 0xff);
  out.Append(b, 4);
}

void
nsHttp2Frame::AppendUint16(nsCString &out, PRUint16 val)
{
  char b[2];
  b[0] = char((val >> 8) & 0xff);
  b[1] = char(val & 0xff);
  out.Append(b, 2);
}

void
nsHttp2Frame::WriteHeader(nsCString &out, PRUint32 length,
                          PRUint8 type, PRUint8 flags, PRUint32 streamId)
{
  char hdr[NS_HTTP2_FRAME_HEADER_SIZE];
  hdr[0] = char((length >> 16) & 0xff);
  hdr[1] = char((length >> 8) & 0xff);
  hdr[2] = char(length & 0xff);
  hdr[3] = char(type);
  hdr[4] = char(flags);
  hdr[5] = char((streamId >> 24) & 0x7f);
  hdr[6] = char((streamId >> 16) & 0xff);
  hdr[7] = char((streamId >> 8) & 0xff);
  hdr[8] = char(streamId & 0xff);
  out.Append(hdr, NS_HTTP2_FRAME_HEADER_SIZE);
}

void
nsHttp2Frame::WriteSettings(nsCString &out, const nsHttp2Setting *settings,
                            PRUint32 count, PRBool ack)
{
  if (ack) {
    WriteHeader(out, 0, NS_HTTP2_FRAME_SETTINGS, NS_HTTP2_FLAG_ACK, 0);
    return;
  }
  PRUint32 payloadLen = count * 6;
  WriteHeader(out, payloadLen, NS_HTTP2_FRAME_SETTINGS, NS_HTTP2_FLAG_NONE, 0);
  PRUint32 i;
  for (i = 0; i < count; ++i) {
    AppendUint16(out, settings[i].id);
    AppendUint32(out, settings[i].value);
  }
}

void
nsHttp2Frame::WriteWindowUpdate(nsCString &out, PRUint32 streamId,
                                PRUint32 increment)
{
  WriteHeader(out, 4, NS_HTTP2_FRAME_WINDOW_UPDATE, NS_HTTP2_FLAG_NONE, streamId);
  AppendUint32(out, increment & 0x7fffffff);
}

void
nsHttp2Frame::WritePing(nsCString &out, const PRUint8 opaque[8], PRBool ack)
{
  WriteHeader(out, 8, NS_HTTP2_FRAME_PING,
              ack ? NS_HTTP2_FLAG_ACK : NS_HTTP2_FLAG_NONE, 0);
  out.Append(NS_REINTERPRET_CAST(const char *, opaque), 8);
}

void
nsHttp2Frame::WriteRstStream(nsCString &out, PRUint32 streamId,
                             PRUint32 errorCode)
{
  WriteHeader(out, 4, NS_HTTP2_FRAME_RST_STREAM, NS_HTTP2_FLAG_NONE, streamId);
  AppendUint32(out, errorCode);
}

void
nsHttp2Frame::WriteGoAway(nsCString &out, PRUint32 lastStreamId,
                          PRUint32 errorCode)
{
  WriteHeader(out, 8, NS_HTTP2_FRAME_GOAWAY, NS_HTTP2_FLAG_NONE, 0);
  AppendUint32(out, lastStreamId & 0x7fffffff);
  AppendUint32(out, errorCode);
}

void
nsHttp2Frame::WriteData(nsCString &out, PRUint32 streamId,
                        const char *data, PRUint32 len, PRBool endStream)
{
  PRUint8 flags = endStream ? NS_HTTP2_FLAG_END_STREAM : NS_HTTP2_FLAG_NONE;
  WriteHeader(out, len, NS_HTTP2_FRAME_DATA, flags, streamId);
  if (len > 0 && data) {
    out.Append(data, len);
  }
}

void
nsHttp2Frame::WriteHeaders(nsCString &out, PRUint32 streamId,
                           const char *headerBlock, PRUint32 len,
                           PRBool endStream, PRUint32 maxFrameSize)
{
  if (maxFrameSize < NS_HTTP2_DEFAULT_MAX_FRAME_SIZE) {
    maxFrameSize = NS_HTTP2_DEFAULT_MAX_FRAME_SIZE;
  }

  PRUint32 firstChunk = (len <= maxFrameSize) ? len : maxFrameSize;
  PRUint8 flags = endStream ? NS_HTTP2_FLAG_END_STREAM : NS_HTTP2_FLAG_NONE;
  if (firstChunk == len) {
    flags |= NS_HTTP2_FLAG_END_HEADERS;
  }

  WriteHeader(out, firstChunk, NS_HTTP2_FRAME_HEADERS, flags, streamId);
  if (firstChunk > 0 && headerBlock) {
    out.Append(headerBlock, firstChunk);
  }

  PRUint32 offset = firstChunk;
  while (offset < len) {
    PRUint32 rem = len - offset;
    PRUint32 chunk = (rem <= maxFrameSize) ? rem : maxFrameSize;
    PRUint8 contFlags = (offset + chunk == len) ? NS_HTTP2_FLAG_END_HEADERS
                                               : NS_HTTP2_FLAG_NONE;
    WriteHeader(out, chunk, NS_HTTP2_FRAME_CONTINUATION, contFlags, streamId);
    out.Append(headerBlock + offset, chunk);
    offset += chunk;
  }
}

PRBool
nsHttp2Frame::ParseSettings(const PRUint8 *payload, PRUint32 len,
                            nsHttp2Setting *outSettings, PRUint32 maxOut,
                            PRUint32 *outCount)
{
  if ((len % 6) != 0) {
    return PR_FALSE;
  }
  PRUint32 total = len / 6;
  PRUint32 n = (total < maxOut) ? total : maxOut;
  PRUint32 i;
  for (i = 0; i < n; ++i) {
    outSettings[i].id = ReadUint16(payload + i * 6);
    outSettings[i].value = ReadUint32(payload + i * 6 + 2);
  }
  *outCount = n;
  return PR_TRUE;
}

PRBool
nsHttp2Frame::ParseWindowUpdate(const PRUint8 *payload, PRUint32 len,
                                PRUint32 *outIncrement)
{
  if (len != 4 || !payload) {
    return PR_FALSE;
  }
  *outIncrement = ReadUint32(payload) & 0x7fffffff;
  return (*outIncrement != 0);
}

PRBool
nsHttp2Frame::ParseRstStream(const PRUint8 *payload, PRUint32 len,
                             PRUint32 *outErrorCode)
{
  if (len != 4 || !payload) {
    return PR_FALSE;
  }
  *outErrorCode = ReadUint32(payload);
  return PR_TRUE;
}

PRBool
nsHttp2Frame::ParseGoAway(const PRUint8 *payload, PRUint32 len,
                          PRUint32 *outLastStreamId, PRUint32 *outErrorCode)
{
  if (len < 8 || !payload) {
    return PR_FALSE;
  }
  *outLastStreamId = ReadUint32(payload) & 0x7fffffff;
  *outErrorCode = ReadUint32(payload + 4);
  return PR_TRUE;
}
