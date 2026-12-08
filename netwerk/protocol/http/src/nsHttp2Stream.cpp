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

#include "nsHttp2Stream.h"
#include "nsHttp2Frame.h"
#include "nsNetError.h"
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
  , mPendingWindowUpdate(0)
  , mSynthHeaderBytesRemaining(0)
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

nsresult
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
      // Return NS_OK so the underlying input stream advances past the header
      // bytes; EncodeAndQueueStreamHeaders exits its loop via HeadersParsed().
      return NS_OK;
    }
  } else {
    mReqBodyBuf.Append(segment, count);
  }
  return NS_OK;
}

nsresult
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

PRUint32
nsHttp2Stream::ConsumeDeliveredBytes(PRUint32 delivered)
{
  if (mSynthHeaderBytesRemaining == 0) {
    return delivered;
  }
  if (delivered <= mSynthHeaderBytesRemaining) {
    mSynthHeaderBytesRemaining -= delivered;
    return 0;
  }
  PRUint32 dataBytes = delivered - mSynthHeaderBytesRemaining;
  mSynthHeaderBytesRemaining = 0;
  return dataBytes;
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
    nsAHttpTransaction *trans = mTrans;
    mTrans = nsnull;
    trans->Close(reason);
    trans->SetConnection(nsnull);
    NS_RELEASE(trans);
  }
}
