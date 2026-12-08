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

#ifndef nsHttp2Session_h__
#define nsHttp2Session_h__

#include "nsAHttpTransaction.h"
#include "nsAHttpConnection.h"
#include "nsHttp2Frame.h"
#include "nsVoidArray.h"
#include "nsString.h"
#include "nsCOMPtr.h"

class nsHttpConnectionInfo;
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

// RFC 9113 HTTP/2 session multiplexer on Necko's socket transport thread.
class nsHttp2Session : public nsAHttpTransaction
                     , public nsAHttpConnection
{
public:
  NS_DECL_ISUPPORTS
  NS_DECL_NSAHTTPTRANSACTION
  NS_DECL_NSAHTTPCONNECTION

  nsHttp2Session();
  virtual ~nsHttp2Session();

  nsresult AddStream(nsAHttpTransaction *trans, PRUint8 caps);

  PRBool CanAcceptStream() const;
  PRBool IsGoAway() const { return mGoAwayReceived; }
  PRBool IsSessionClosed() const { return mClosed; }
  PRUint32 ActiveStreamCount() const { return PRUint32(mStreams.Count()); }
  PRInt32 PeerInitialWindowSize() const { return mPeerInitialWindowSize; }

private:
  nsHttp2Stream *FindStream(PRUint32 streamId);
  void RemoveStream(nsHttp2Stream *stream, nsresult reason);
  nsresult PumpOutboundStreams();
  nsresult EncodeAndQueueStreamHeaders(nsHttp2Stream *stream);
  nsresult FlushStreamBody(nsHttp2Stream *stream);

  nsresult ProcessIncomingFrame();
  nsresult HandleSettingsFrame(const nsHttp2FrameHeader &hdr,
                               const PRUint8 *payload, PRUint32 len);
  nsresult HandleWindowUpdateFrame(const nsHttp2FrameHeader &hdr,
                                   const PRUint8 *payload, PRUint32 len);
  nsresult HandlePingFrame(const nsHttp2FrameHeader &hdr,
                           const PRUint8 *payload, PRUint32 len);
  nsresult HandleRstStreamFrame(const nsHttp2FrameHeader &hdr,
                                const PRUint8 *payload, PRUint32 len);
  nsresult HandleGoAwayFrame(const nsHttp2FrameHeader &hdr,
                             const PRUint8 *payload, PRUint32 len);
  nsresult HandleHeadersOrContinuation(const nsHttp2FrameHeader &hdr,
                                       const PRUint8 *payload, PRUint32 len);
  nsresult HandleDataFrame(const nsHttp2FrameHeader &hdr,
                           const PRUint8 *payload, PRUint32 len);
  nsresult DeliverStreamResponse(nsHttp2Stream *stream);
  void     MaybeSendSessionWindowUpdate(PRUint32 consumed);
  void     MaybeReclaimIfIdle();

  nsAHttpConnection *mConnection;
  nsVoidArray        mStreams;
  nsVoidArray        mReadyForWrite;

  nsCString          mOutputBuf;
  PRUint32           mOutputOffset;

  nsHttp2FrameParser mFrameParser;

  // Reassembly buffer for HEADERS + CONTINUATION sequence
  nsCString          mHeaderBlockBuf;
  PRUint32           mHeaderBlockStreamId;
  PRBool             mHeaderBlockEndStream;

  PRUint32           mNextStreamId;
  PRUint32           mMaxConcurrentStreams;
  PRInt32            mPeerInitialWindowSize;
  PRUint32           mPeerMaxFrameSize;
  PRInt32            mSendWindow;
  PRInt32            mRecvWindow;
  PRUint32           mGoAwayLastStreamId;
  PRPackedBool       mPrefaceSent;
  PRPackedBool       mGoAwayReceived;
  PRPackedBool       mClosed;
  PRPackedBool       mInWriteSegments;
};

#endif // nsHttp2Session_h__
