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

#include "nsHttp2Session.h"
#include "nsHttp2Hpack.h"
#include "nsHttpTransaction.h"
#include "nsHttpConnectionInfo.h"
#include "nsHttp.h"
#include "nsNetError.h"
#include "nsIInterfaceRequestor.h"
#include <string.h>

//-----------------------------------------------------------------------------
// nsHttp2Stream
//-----------------------------------------------------------------------------

nsHttp2Stream::nsHttp2Stream(nsHttp2Session *session,
                             nsAHttpTransaction *trans,
                             PRUint32 streamId,
                             PRInt32 initialSendWindow)
  : mSession(session)
  , mTrans(trans)
  , mStreamId(streamId)
  , mSendWindow(initialSendWindow)
  , mRecvWindow(NS_HTTP2_DEFAULT_WINDOW_SIZE)
  , mRespOffset(0)
  , mHeadersParsed(PR_FALSE)
  , mHeadersSent(PR_FALSE)
  , mReqBodyDone(PR_FALSE)
  , mRespHeadersDone(PR_FALSE)
  , mRemoteEndStream(PR_FALSE)
  , mClosed(PR_FALSE)
{
  NS_IF_ADDREF(mTrans);
}

nsHttp2Stream::~nsHttp2Stream()
{
  NS_IF_RELEASE(mTrans);
}

NS_METHOD
nsHttp2Stream::OnReadSegment(const char *segment,
                             PRUint32 count,
                             PRUint32 *countRead)
{
  *countRead = count;
  if (count == 0) {
    return NS_OK;
  }

  if (!mHeadersParsed) {
    mReqHeaderBuf.Append(segment, count);
    PRInt32 sep = mReqHeaderBuf.Find("\r\n\r\n");
    if (sep >= 0) {
      PRUint32 bodyStart = PRUint32(sep) + 4;
      if (bodyStart < mReqHeaderBuf.Length()) {
        mReqBodyBuf.Append(mReqHeaderBuf.get() + bodyStart,
                           mReqHeaderBuf.Length() - bodyStart);
      }
      mReqHeaderBuf.Truncate(bodyStart);
      mHeadersParsed = PR_TRUE;
      // Stop reading further body bytes until headers are queued.
      return NS_BASE_STREAM_CLOSED;
    }
  } else {
    mReqBodyBuf.Append(segment, count);
  }
  return NS_OK;
}

NS_METHOD
nsHttp2Stream::OnWriteSegment(char *segment,
                              PRUint32 count,
                              PRUint32 *countWritten)
{
  PRUint32 avail = mRespBuf.Length() - mRespOffset;
  if (avail == 0) {
    *countWritten = 0;
    return mRemoteEndStream ? NS_BASE_STREAM_CLOSED : NS_BASE_STREAM_WOULD_BLOCK;
  }

  PRUint32 toCopy = (avail < count) ? avail : count;
  memcpy(segment, mRespBuf.get() + mRespOffset, toCopy);
  mRespOffset += toCopy;
  *countWritten = toCopy;
  return NS_OK;
}

void
nsHttp2Stream::CompactRespBuf()
{
  if (mRespOffset == 0) {
    return;
  }
  if (mRespOffset >= mRespBuf.Length()) {
    mRespBuf.Truncate();
    mRespOffset = 0;
  } else if (mRespOffset > 8192) {
    mRespBuf.Cut(0, mRespOffset);
    mRespOffset = 0;
  }
}

void
nsHttp2Stream::Close(nsresult reason)
{
  if (mClosed) {
    return;
  }
  mClosed = PR_TRUE;
  if (mTrans) {
    mTrans->Close(reason);
    NS_RELEASE(mTrans);
  }
}

//-----------------------------------------------------------------------------
// nsHttp2Session
//-----------------------------------------------------------------------------

NS_IMPL_THREADSAFE_ADDREF(nsHttp2Session)
NS_IMPL_THREADSAFE_RELEASE(nsHttp2Session)

NS_INTERFACE_MAP_BEGIN(nsHttp2Session)
  NS_INTERFACE_MAP_ENTRY_AMBIGUOUS(nsISupports, nsAHttpConnection)
NS_INTERFACE_MAP_END

nsHttp2Session::nsHttp2Session()
  : mConnection(nsnull)
  , mOutputOffset(0)
  , mHeaderBlockStreamId(0)
  , mHeaderBlockEndStream(PR_FALSE)
  , mNextStreamId(1)
  , mMaxConcurrentStreams(100)
  , mPeerInitialWindowSize(NS_HTTP2_DEFAULT_WINDOW_SIZE)
  , mPeerMaxFrameSize(NS_HTTP2_DEFAULT_MAX_FRAME_SIZE)
  , mSendWindow(NS_HTTP2_DEFAULT_WINDOW_SIZE)
  , mRecvWindow(NS_HTTP2_DEFAULT_WINDOW_SIZE)
  , mGoAwayLastStreamId(0)
  , mPrefaceSent(PR_FALSE)
  , mGoAwayReceived(PR_FALSE)
  , mClosed(PR_FALSE)
  , mInWriteSegments(PR_FALSE)
{
}

nsHttp2Session::~nsHttp2Session()
{
  PRInt32 i;
  for (i = 0; i < mStreams.Count(); ++i) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[i]);
    s->Close(NS_ERROR_ABORT);
    delete s;
  }
  mStreams.Clear();
  mReadyForWrite.Clear();
  NS_IF_RELEASE(mConnection);
}

PRBool
nsHttp2Session::CanAcceptStream() const
{
  if (mClosed || mGoAwayReceived) {
    return PR_FALSE;
  }
  return PRUint32(mStreams.Count()) < mMaxConcurrentStreams;
}

nsresult
nsHttp2Session::AddStream(nsAHttpTransaction *trans, PRUint8 caps)
{
  if (!trans || mClosed || mGoAwayReceived) {
    return NS_ERROR_FAILURE;
  }

  PRUint32 streamId = mNextStreamId;
  mNextStreamId += 2;

  nsHttp2Stream *stream =
    new nsHttp2Stream(this, trans, streamId, mPeerInitialWindowSize);
  if (!stream) {
    return NS_ERROR_OUT_OF_MEMORY;
  }

  trans->SetConnection(this);
  mStreams.AppendElement(stream);
  mReadyForWrite.AppendElement(stream);

  if (mConnection) {
    mConnection->ResumeSend();
  }
  return NS_OK;
}

nsHttp2Stream *
nsHttp2Session::FindStream(PRUint32 streamId)
{
  PRInt32 i;
  for (i = 0; i < mStreams.Count(); ++i) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[i]);
    if (s->StreamId() == streamId) {
      return s;
    }
  }
  return nsnull;
}

void
nsHttp2Session::RemoveStream(nsHttp2Stream *stream, nsresult reason)
{
  mReadyForWrite.RemoveElement(stream);
  mStreams.RemoveElement(stream);
  stream->Close(reason);
  delete stream;
}

//-----------------------------------------------------------------------------
// nsAHttpTransaction
//-----------------------------------------------------------------------------

void
nsHttp2Session::SetConnection(nsAHttpConnection *conn)
{
  NS_IF_RELEASE(mConnection);
  mConnection = conn;
  NS_IF_ADDREF(mConnection);
}

void
nsHttp2Session::GetSecurityCallbacks(nsIInterfaceRequestor **cb)
{
  *cb = nsnull;
  if (mStreams.Count() > 0) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[0]);
    if (s->Transaction()) {
      s->Transaction()->GetSecurityCallbacks(cb);
    }
  }
}

void
nsHttp2Session::OnTransportStatus(nsresult status, PRUint64 progress)
{
  PRInt32 i;
  for (i = 0; i < mStreams.Count(); ++i) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[i]);
    if (s->Transaction()) {
      s->Transaction()->OnTransportStatus(status, progress);
    }
  }
}

PRBool
nsHttp2Session::IsDone()
{
  return mClosed;
}

nsresult
nsHttp2Session::Status()
{
  return mClosed ? NS_BASE_STREAM_CLOSED : NS_OK;
}

PRUint32
nsHttp2Session::Available()
{
  return mOutputBuf.Length() - mOutputOffset;
}

nsresult
nsHttp2Session::EncodeAndQueueStreamHeaders(nsHttp2Stream *stream)
{
  PRUint32 n = 0;
  while (!stream->HeadersParsed()) {
    nsresult rv = stream->Transaction()->ReadSegments(stream, 4096, &n);
    if (rv == NS_BASE_STREAM_CLOSED || (NS_SUCCEEDED(rv) && n == 0)) {
      stream->MarkHeadersParsed();
      break;
    }
    if (rv == NS_BASE_STREAM_WOULD_BLOCK) {
      return NS_BASE_STREAM_WOULD_BLOCK;
    }
    if (NS_FAILED(rv)) {
      return rv;
    }
  }

  nsHttpTransaction *httpTrans =
    NS_STATIC_CAST(nsHttpTransaction *, stream->Transaction());
  nsHttpConnectionInfo *ci = nsnull;
  GetConnectionInfo(&ci);

  nsCString hpackBlock;
  nsresult rv = nsHttp2Hpack::EncodeRequest(httpTrans->RequestHead(), ci, hpackBlock);
  NS_IF_RELEASE(ci);
  if (NS_FAILED(rv)) {
    return rv;
  }

  PRBool hasBody = (stream->ReqBodyBuf().Length() > 0) ||
                   (stream->Transaction()->Available() > 0);
  nsHttp2Frame::WriteHeaders(mOutputBuf, stream->StreamId(),
                             hpackBlock.get(), hpackBlock.Length(),
                             !hasBody, mPeerMaxFrameSize);
  stream->SetHeadersSent();
  if (!hasBody) {
    stream->SetReqBodyDone();
  }
  return NS_OK;
}

nsresult
nsHttp2Session::FlushStreamBody(nsHttp2Stream *stream)
{
  while (!stream->ReqBodyDone()) {
    if (stream->ReqBodyBuf().IsEmpty()) {
      PRUint32 n = 0;
      nsresult rv = stream->Transaction()->ReadSegments(stream, 8192, &n);
      if (rv == NS_BASE_STREAM_CLOSED || (NS_SUCCEEDED(rv) && n == 0)) {
        nsHttp2Frame::WriteData(mOutputBuf, stream->StreamId(),
                                nsnull, 0, PR_TRUE);
        stream->SetReqBodyDone();
        return NS_OK;
      }
      if (rv == NS_BASE_STREAM_WOULD_BLOCK) {
        return NS_BASE_STREAM_WOULD_BLOCK;
      }
      if (NS_FAILED(rv)) {
        return rv;
      }
    }

    PRInt32 win = (mSendWindow < stream->SendWindow())
                  ? mSendWindow : stream->SendWindow();
    if (win <= 0) {
      return NS_BASE_STREAM_WOULD_BLOCK;
    }

    PRUint32 avail = stream->ReqBodyBuf().Length();
    PRUint32 chunk = avail;
    if (PRInt32(chunk) > win) {
      chunk = PRUint32(win);
    }
    if (chunk > mPeerMaxFrameSize) {
      chunk = mPeerMaxFrameSize;
    }

    PRBool doneAfter = (chunk == avail) &&
                       (stream->Transaction()->Available() == 0);
    nsHttp2Frame::WriteData(mOutputBuf, stream->StreamId(),
                            stream->ReqBodyBuf().get(), chunk, doneAfter);
    stream->ReqBodyBuf().Cut(0, chunk);
    mSendWindow -= PRInt32(chunk);
    stream->AdjustSendWindow(-PRInt32(chunk));

    if (doneAfter) {
      stream->SetReqBodyDone();
    }
  }
  return NS_OK;
}

nsresult
nsHttp2Session::PumpOutboundStreams()
{
  if (!mPrefaceSent) {
    mPrefaceSent = PR_TRUE;
    mOutputBuf.AppendLiteral(NS_HTTP2_CONNECTION_PREFACE);
    nsHttp2Setting localSettings[3];
    localSettings[0].id = NS_HTTP2_SETTINGS_HEADER_TABLE_SIZE;
    localSettings[0].value = 0;
    localSettings[1].id = NS_HTTP2_SETTINGS_ENABLE_PUSH;
    localSettings[1].value = 0;
    localSettings[2].id = NS_HTTP2_SETTINGS_INITIAL_WINDOW_SIZE;
    localSettings[2].value = NS_HTTP2_DEFAULT_WINDOW_SIZE;
    nsHttp2Frame::WriteSettings(mOutputBuf, localSettings, 3, PR_FALSE);
  }

  PRInt32 i = 0;
  while (i < mReadyForWrite.Count()) {
    nsHttp2Stream *stream = NS_STATIC_CAST(nsHttp2Stream *, mReadyForWrite[i]);
    nsresult rv = NS_OK;
    if (!stream->HeadersSent()) {
      rv = EncodeAndQueueStreamHeaders(stream);
    }
    if (NS_SUCCEEDED(rv) && stream->HeadersSent() && !stream->ReqBodyDone()) {
      rv = FlushStreamBody(stream);
    }
    if (stream->ReqBodyDone()) {
      mReadyForWrite.RemoveElementAt(i);
      continue;
    }
    if (NS_FAILED(rv) && rv != NS_BASE_STREAM_WOULD_BLOCK) {
      nsHttp2Frame::WriteRstStream(mOutputBuf, stream->StreamId(),
                                   NS_HTTP2_CANCEL);
      RemoveStream(stream, rv);
      continue;
    }
    ++i;
  }
  return NS_OK;
}

nsresult
nsHttp2Session::ReadSegments(nsAHttpSegmentReader *reader,
                             PRUint32 count,
                             PRUint32 *countRead)
{
  *countRead = 0;
  if (mClosed) {
    return NS_BASE_STREAM_CLOSED;
  }

  if (mOutputOffset >= mOutputBuf.Length()) {
    mOutputBuf.Truncate();
    mOutputOffset = 0;
    PumpOutboundStreams();
  }

  PRUint32 avail = mOutputBuf.Length() - mOutputOffset;
  if (avail == 0) {
    return NS_BASE_STREAM_WOULD_BLOCK;
  }

  PRUint32 toSend = (avail < count) ? avail : count;
  nsresult rv = reader->OnReadSegment(mOutputBuf.get() + mOutputOffset,
                                      toSend, countRead);
  if (NS_SUCCEEDED(rv)) {
    mOutputOffset += *countRead;
    if (mOutputOffset >= mOutputBuf.Length()) {
      mOutputBuf.Truncate();
      mOutputOffset = 0;
    }
  }
  return rv;
}

nsresult
nsHttp2Session::WriteSegments(nsAHttpSegmentWriter *writer,
                              PRUint32 count,
                              PRUint32 *countWritten)
{
  *countWritten = 0;
  if (mClosed) {
    return NS_BASE_STREAM_CLOSED;
  }

  char buf[8192];
  PRUint32 toRead = (count < sizeof(buf)) ? count : sizeof(buf);
  PRUint32 n = 0;
  nsresult rv = writer->OnWriteSegment(buf, toRead, &n);
  if (NS_FAILED(rv) || n == 0) {
    return rv;
  }
  *countWritten = n;

  mInWriteSegments = PR_TRUE;
  PRUint32 pos = 0;
  while (pos < n) {
    PRUint32 consumed = 0;
    rv = mFrameParser.Feed(buf + pos, n - pos, &consumed);
    pos += consumed;
    if (NS_FAILED(rv)) {
      mInWriteSegments = PR_FALSE;
      return rv;
    }
    if (mFrameParser.IsComplete()) {
      rv = ProcessIncomingFrame();
      mFrameParser.Reset();
      if (NS_FAILED(rv)) {
        mInWriteSegments = PR_FALSE;
        return rv;
      }
    }
    if (consumed == 0) {
      break;
    }
  }
  mInWriteSegments = PR_FALSE;

  if (mOutputBuf.Length() > mOutputOffset && mConnection) {
    mConnection->ResumeSend();
  }

  MaybeReclaimIfIdle();
  return NS_OK;
}

nsresult
nsHttp2Session::ProcessIncomingFrame()
{
  const nsHttp2FrameHeader &hdr = mFrameParser.Header();
  const PRUint8 *payload = mFrameParser.Payload();
  PRUint32 len = mFrameParser.PayloadLength();

  switch (hdr.type) {
    case NS_HTTP2_FRAME_SETTINGS:
      return HandleSettingsFrame(hdr, payload, len);
    case NS_HTTP2_FRAME_WINDOW_UPDATE:
      return HandleWindowUpdateFrame(hdr, payload, len);
    case NS_HTTP2_FRAME_PING:
      return HandlePingFrame(hdr, payload, len);
    case NS_HTTP2_FRAME_RST_STREAM:
      return HandleRstStreamFrame(hdr, payload, len);
    case NS_HTTP2_FRAME_GOAWAY:
      return HandleGoAwayFrame(hdr, payload, len);
    case NS_HTTP2_FRAME_HEADERS:
    case NS_HTTP2_FRAME_CONTINUATION:
      return HandleHeadersOrContinuation(hdr, payload, len);
    case NS_HTTP2_FRAME_DATA:
      return HandleDataFrame(hdr, payload, len);
    default:
      // Ignore PRIORITY and unknown extension frames per RFC 9113.
      return NS_OK;
  }
}

nsresult
nsHttp2Session::HandleSettingsFrame(const nsHttp2FrameHeader &hdr,
                                    const PRUint8 *payload, PRUint32 len)
{
  if (hdr.flags & NS_HTTP2_FLAG_ACK) {
    return NS_OK;
  }
  nsHttp2Setting settings[16];
  PRUint32 count = 0;
  if (!nsHttp2Frame::ParseSettings(payload, len, settings, 16, &count)) {
    return NS_ERROR_NET_RESET;
  }
  PRUint32 i;
  for (i = 0; i < count; ++i) {
    switch (settings[i].id) {
      case NS_HTTP2_SETTINGS_MAX_CONCURRENT_STREAMS:
        mMaxConcurrentStreams = settings[i].value;
        break;
      case NS_HTTP2_SETTINGS_INITIAL_WINDOW_SIZE: {
        PRInt32 newWin = PRInt32(settings[i].value);
        PRInt32 delta = newWin - mPeerInitialWindowSize;
        mPeerInitialWindowSize = newWin;
        PRInt32 j;
        for (j = 0; j < mStreams.Count(); ++j) {
          nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[j]);
          s->AdjustSendWindow(delta);
        }
        break;
      }
      case NS_HTTP2_SETTINGS_MAX_FRAME_SIZE:
        if (settings[i].value >= NS_HTTP2_DEFAULT_MAX_FRAME_SIZE &&
            settings[i].value <= NS_HTTP2_MAX_ALLOWED_FRAME_SIZE) {
          mPeerMaxFrameSize = settings[i].value;
          mFrameParser.SetMaxFrameSize(settings[i].value);
        }
        break;
      default:
        break;
    }
  }
  nsHttp2Frame::WriteSettings(mOutputBuf, nsnull, 0, PR_TRUE);
  return NS_OK;
}

nsresult
nsHttp2Session::HandleWindowUpdateFrame(const nsHttp2FrameHeader &hdr,
                                        const PRUint8 *payload, PRUint32 len)
{
  PRUint32 inc = 0;
  if (!nsHttp2Frame::ParseWindowUpdate(payload, len, &inc)) {
    return NS_ERROR_NET_RESET;
  }
  if (hdr.streamId == 0) {
    mSendWindow += PRInt32(inc);
  } else {
    nsHttp2Stream *s = FindStream(hdr.streamId);
    if (s) {
      s->AdjustSendWindow(PRInt32(inc));
    }
  }
  if (mReadyForWrite.Count() > 0 && mConnection) {
    mConnection->ResumeSend();
  }
  return NS_OK;
}

nsresult
nsHttp2Session::HandlePingFrame(const nsHttp2FrameHeader &hdr,
                                const PRUint8 *payload, PRUint32 len)
{
  if (len != 8 || !payload) {
    return NS_ERROR_NET_RESET;
  }
  if (!(hdr.flags & NS_HTTP2_FLAG_ACK)) {
    nsHttp2Frame::WritePing(mOutputBuf, payload, PR_TRUE);
  }
  return NS_OK;
}

nsresult
nsHttp2Session::HandleRstStreamFrame(const nsHttp2FrameHeader &hdr,
                                     const PRUint8 *payload, PRUint32 len)
{
  PRUint32 errCode = 0;
  if (!nsHttp2Frame::ParseRstStream(payload, len, &errCode)) {
    return NS_ERROR_NET_RESET;
  }
  nsHttp2Stream *s = FindStream(hdr.streamId);
  if (s) {
    // Closing with NS_ERROR_NET_RESET allows nsHttpTransaction::Restart()
    // to retry cleanly if no response data was received yet.
    RemoveStream(s, NS_ERROR_NET_RESET);
  }
  return NS_OK;
}

nsresult
nsHttp2Session::HandleGoAwayFrame(const nsHttp2FrameHeader &hdr,
                                  const PRUint8 *payload, PRUint32 len)
{
  PRUint32 lastId = 0;
  PRUint32 errCode = 0;
  if (!nsHttp2Frame::ParseGoAway(payload, len, &lastId, &errCode)) {
    return NS_ERROR_NET_RESET;
  }
  mGoAwayReceived = PR_TRUE;
  mGoAwayLastStreamId = lastId;

  PRInt32 i = 0;
  while (i < mStreams.Count()) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[i]);
    if (s->StreamId() > lastId) {
      RemoveStream(s, NS_ERROR_NET_RESET);
      continue;
    }
    ++i;
  }
  return NS_OK;
}

nsresult
nsHttp2Session::HandleHeadersOrContinuation(const nsHttp2FrameHeader &hdr,
                                            const PRUint8 *payload, PRUint32 len)
{
  if (hdr.type == NS_HTTP2_FRAME_HEADERS) {
    mHeaderBlockBuf.Truncate();
    mHeaderBlockStreamId = hdr.streamId;
    mHeaderBlockEndStream = (hdr.flags & NS_HTTP2_FLAG_END_STREAM) != 0;
  } else if (hdr.streamId != mHeaderBlockStreamId) {
    return NS_ERROR_NET_RESET;
  }

  if (len > 0 && payload) {
    mHeaderBlockBuf.Append(NS_REINTERPRET_CAST(const char *, payload), len);
  }

  if (!(hdr.flags & NS_HTTP2_FLAG_END_HEADERS)) {
    return NS_OK;
  }

  nsHttp2Stream *s = FindStream(mHeaderBlockStreamId);
  if (!s) {
    mHeaderBlockBuf.Truncate();
    return NS_OK;
  }

  nsCString http1Hdrs;
  PRUint16 status = 0;
  nsresult rv = nsHttp2Hpack::DecodeResponse(
    NS_REINTERPRET_CAST(const PRUint8 *, mHeaderBlockBuf.get()),
    mHeaderBlockBuf.Length(), http1Hdrs, &status);
  mHeaderBlockBuf.Truncate();
  if (NS_FAILED(rv)) {
    return rv;
  }

  // Informational 1xx headers are ignored before final response headers.
  if (status >= 100 && status < 200) {
    return NS_OK;
  }

  s->RespBuf().Append(http1Hdrs);
  s->SetRespHeadersDone();
  if (mHeaderBlockEndStream) {
    s->SetRemoteEndStream();
  }
  return DeliverStreamResponse(s);
}

nsresult
nsHttp2Session::HandleDataFrame(const nsHttp2FrameHeader &hdr,
                                const PRUint8 *payload, PRUint32 len)
{
  nsHttp2Stream *s = FindStream(hdr.streamId);
  PRUint32 rawLen = mFrameParser.RawPayloadLength();
  if (rawLen > 0) {
    MaybeSendSessionWindowUpdate(rawLen);
  }

  if (!s) {
    return NS_OK;
  }

  if (len > 0 && payload) {
    s->RespBuf().Append(NS_REINTERPRET_CAST(const char *, payload), len);
  }
  if (rawLen > 0) {
    s->ConsumeRecvWindow(PRInt32(rawLen));
    if (s->RecvWindow() < (NS_HTTP2_DEFAULT_WINDOW_SIZE / 2)) {
      PRInt32 inc = NS_HTTP2_DEFAULT_WINDOW_SIZE - s->RecvWindow();
      s->AddRecvWindow(inc);
      nsHttp2Frame::WriteWindowUpdate(mOutputBuf, s->StreamId(), PRUint32(inc));
    }
  }
  if (hdr.flags & NS_HTTP2_FLAG_END_STREAM) {
    s->SetRemoteEndStream();
  }
  return DeliverStreamResponse(s);
}

void
nsHttp2Session::MaybeSendSessionWindowUpdate(PRUint32 consumed)
{
  mRecvWindow -= PRInt32(consumed);
  if (mRecvWindow < (NS_HTTP2_DEFAULT_WINDOW_SIZE / 2)) {
    PRInt32 inc = NS_HTTP2_DEFAULT_WINDOW_SIZE - mRecvWindow;
    mRecvWindow += inc;
    nsHttp2Frame::WriteWindowUpdate(mOutputBuf, 0, PRUint32(inc));
  }
}

nsresult
nsHttp2Session::DeliverStreamResponse(nsHttp2Stream *stream)
{
  while (stream->RespOffset() < stream->RespBuf().Length()) {
    PRUint32 n = 0;
    nsresult rv = stream->Transaction()->WriteSegments(stream, 8192, &n);
    if (rv == NS_BASE_STREAM_WOULD_BLOCK || (NS_SUCCEEDED(rv) && n == 0)) {
      break;
    }
    if (NS_FAILED(rv)) {
      RemoveStream(stream, rv);
      return NS_OK;
    }
  }
  stream->CompactRespBuf();

  if (stream->RemoteEndStream() &&
      stream->RespOffset() >= stream->RespBuf().Length()) {
    RemoveStream(stream, NS_OK);
  }
  return NS_OK;
}

void
nsHttp2Session::MaybeReclaimIfIdle()
{
  if (mStreams.Count() == 0 && mConnection && !mInWriteSegments) {
    nsAHttpConnection *conn = mConnection;
    conn->CloseTransaction(this, mGoAwayReceived ? NS_ERROR_NET_RESET : NS_OK);
  }
}

void
nsHttp2Session::Close(nsresult reason)
{
  if (NS_FAILED(reason) || mGoAwayReceived) {
    mClosed = PR_TRUE;
    nsresult streamReason = NS_FAILED(reason) ? reason : NS_ERROR_NET_RESET;
    while (mStreams.Count() > 0) {
      nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[0]);
      RemoveStream(s, streamReason);
    }
  }
  NS_IF_RELEASE(mConnection);
}

//-----------------------------------------------------------------------------
// nsAHttpConnection (for child nsHttpTransaction streams)
//-----------------------------------------------------------------------------

nsresult
nsHttp2Session::OnHeadersAvailable(nsAHttpTransaction *trans,
                                   nsHttpRequestHead *reqHead,
                                   nsHttpResponseHead *respHead,
                                   PRBool *reset)
{
  *reset = PR_FALSE;
  return NS_OK;
}

nsresult
nsHttp2Session::ResumeSend()
{
  if (mConnection) {
    return mConnection->ResumeSend();
  }
  return NS_OK;
}

nsresult
nsHttp2Session::ResumeRecv()
{
  PRInt32 i = 0;
  while (i < mStreams.Count()) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[i]);
    if (s->RespOffset() < s->RespBuf().Length() || s->RemoteEndStream()) {
      PRInt32 before = mStreams.Count();
      DeliverStreamResponse(s);
      if (mStreams.Count() < before) {
        continue;
      }
    }
    ++i;
  }
  MaybeReclaimIfIdle();
  if (mConnection) {
    return mConnection->ResumeRecv();
  }
  return NS_OK;
}

void
nsHttp2Session::CloseTransaction(nsAHttpTransaction *trans, nsresult reason)
{
  PRInt32 i;
  for (i = 0; i < mStreams.Count(); ++i) {
    nsHttp2Stream *s = NS_STATIC_CAST(nsHttp2Stream *, mStreams[i]);
    if (s->Transaction() == trans) {
      if (NS_FAILED(reason) && !mClosed) {
        nsHttp2Frame::WriteRstStream(mOutputBuf, s->StreamId(), NS_HTTP2_CANCEL);
        if (mConnection) {
          mConnection->ResumeSend();
        }
      }
      RemoveStream(s, reason);
      break;
    }
  }
  MaybeReclaimIfIdle();
}

void
nsHttp2Session::GetConnectionInfo(nsHttpConnectionInfo **ci)
{
  if (mConnection) {
    mConnection->GetConnectionInfo(ci);
  } else {
    *ci = nsnull;
  }
}

void
nsHttp2Session::GetSecurityInfo(nsISupports **secinfo)
{
  if (mConnection) {
    mConnection->GetSecurityInfo(secinfo);
  } else {
    *secinfo = nsnull;
  }
}

PRBool
nsHttp2Session::IsPersistent()
{
  return PR_TRUE;
}

PRBool
nsHttp2Session::IsReused()
{
  return PR_TRUE;
}

nsresult
nsHttp2Session::PushBack(const char *data, PRUint32 length)
{
  return NS_ERROR_UNEXPECTED;
}
