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

#ifndef nsHttp2Stream_h__
#define nsHttp2Stream_h__

#include "nsAHttpTransaction.h"
#include "nsString.h"

class nsHttp2Session;

// Adapts a single nsHttpTransaction to/from an HTTP/2 stream.
class nsHttp2Stream : public nsAHttpSegmentReader
                    , public nsAHttpSegmentWriter
{
public:
  nsHttp2Stream(nsHttp2Session *session,
                nsAHttpTransaction *trans,
                PRUint32 streamId,
                PRInt32 initialSendWindow);
  virtual ~nsHttp2Stream();

  NS_DECL_NSAHTTPSEGMENTREADER
  NS_DECL_NSAHTTPSEGMENTWRITER

  PRUint32 StreamId() const { return mStreamId; }
  nsAHttpTransaction *Transaction() const { return mTrans; }

  PRInt32 SendWindow() const { return mSendWindow; }
  void AdjustSendWindow(PRInt32 delta) { mSendWindow += delta; }

  PRInt32 RecvWindow() const { return mRecvWindow; }
  void ConsumeRecvWindow(PRInt32 bytes) { mRecvWindow -= bytes; }
  void AddRecvWindow(PRInt32 bytes) { mRecvWindow += bytes; }

  PRUint32 PendingWindowUpdate() const { return mPendingWindowUpdate; }
  void AddPendingWindowUpdate(PRUint32 bytes) { mPendingWindowUpdate += bytes; }
  void ResetPendingWindowUpdate() { mPendingWindowUpdate = 0; }

  PRUint32 SynthHeaderBytesRemaining() const { return mSynthHeaderBytesRemaining; }
  void AddSynthHeaderBytes(PRUint32 bytes) { mSynthHeaderBytesRemaining += bytes; }
  PRUint32 ConsumeDeliveredBytes(PRUint32 delivered);

  PRBool HeadersSent() const { return mHeadersSent; }
  void SetHeadersSent() { mHeadersSent = PR_TRUE; }

  PRBool ReqBodyDone() const { return mReqBodyDone; }
  void SetReqBodyDone() { mReqBodyDone = PR_TRUE; }

  PRBool RespHeadersDone() const { return mRespHeadersDone; }
  void SetRespHeadersDone() { mRespHeadersDone = PR_TRUE; }

  PRBool RemoteEndStream() const { return mRemoteEndStream; }
  void SetRemoteEndStream() { mRemoteEndStream = PR_TRUE; }

  PRBool HeadersParsed() const { return mHeadersParsed; }
  void MarkHeadersParsed() { mHeadersParsed = PR_TRUE; }

  nsCString &ReqHeaderBuf() { return mReqHeaderBuf; }
  nsCString &ReqBodyBuf() { return mReqBodyBuf; }
  nsCString &RespBuf() { return mRespBuf; }
  PRUint32 RespOffset() const { return mRespOffset; }
  void AdvanceRespOffset(PRUint32 n) { mRespOffset += n; }
  void CompactRespBuf();

  void Close(nsresult reason);

private:
  nsHttp2Session     *mSession;
  nsAHttpTransaction *mTrans;
  PRUint32            mStreamId;
  PRInt32             mSendWindow;
  PRInt32             mRecvWindow;
  PRUint32            mPendingWindowUpdate;
  PRUint32            mSynthHeaderBytesRemaining;
  nsCString           mReqHeaderBuf;
  nsCString           mReqBodyBuf;
  nsCString           mRespBuf;
  PRUint32            mRespOffset;
  PRPackedBool        mHeadersParsed;
  PRPackedBool        mHeadersSent;
  PRPackedBool        mReqBodyDone;
  PRPackedBool        mRespHeadersDone;
  PRPackedBool        mRemoteEndStream;
  PRPackedBool        mClosed;
};

#endif // nsHttp2Stream_h__
