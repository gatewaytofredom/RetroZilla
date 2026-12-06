/* -*- Mode: C; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* Minimal C89/C++98 NSPR typedef subset for standalone gfx/tests harnesses
 * compiled without an objdir (never added to Gecko's normal INCLUDES). */

#ifndef RZ_STANDALONE_PRTYPES_H
#define RZ_STANDALONE_PRTYPES_H

typedef unsigned char PRUint8;
typedef signed char PRInt8;
typedef unsigned short PRUint16;
typedef short PRInt16;
typedef unsigned int PRUint32;
typedef int PRInt32;
typedef int PRIntn;
typedef int PRBool;

typedef PRInt16 int16;
typedef PRInt32 int32;
typedef PRUint8 uint8;
typedef PRUint16 uint16;
typedef PRUint32 uint32;

#define PR_TRUE  1
#define PR_FALSE 0

#ifdef __cplusplus
#define PR_BEGIN_EXTERN_C extern "C" {
#define PR_END_EXTERN_C   }
#else
#define PR_BEGIN_EXTERN_C
#define PR_END_EXTERN_C
#endif

#define PR_EXTERN(type) extern type

#endif /* RZ_STANDALONE_PRTYPES_H */
