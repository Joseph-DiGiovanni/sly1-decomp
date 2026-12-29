// SPDX-License-Identifier: CC0-1.0
// The functions and globals of remote_call.cpp.
#ifndef REMOTE_CALL_H
#define REMOTE_CALL_H

#include "common.h"
#include "sdk/remote_call_client.h"

struct RemoteCallClient;

#ifdef __cplusplus
extern "C" {
#endif
void InitRemoteCalls(s32 mode);
s32 BindRemoteService(struct RemoteCallClient* client, u32 serviceId, s32 mode);
s32 IsRemoteCallPending(struct RemoteCallClient* client);
#ifdef __cplusplus
}

struct RemoteCallPacket;
struct RemoteCallState;
struct ServiceRecord;

void ShutDownRemoteCalls(void);
RemoteCallPacket* TakeRequestPacket(RemoteCallState* state);
void FreeRequestPacket(RemoteCallPacket* packet);
RemoteCallPacket* NextReplyPacket(RemoteCallState* state);
void HandleRemoteCallReply(RemoteCallPacket* packet);
void AnswerMemoryRead(RemoteCallPacket* packet, RemoteCallState* state);
ServiceRecord* FindRemoteService(u32 id, RemoteCallState* state);
void AnswerServiceLookup(RemoteCallPacket* packet, RemoteCallState* state);
void QueueServiceCall(RemoteCallPacket* packet);
extern s32 g_remoteCallsReady;
#endif

#endif
