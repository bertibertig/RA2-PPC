// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Base64 (RFC 1521 alphabet, '=' padding) for the INI UU blocks
// ("Digest", "PublicKey", ... sections). Written from the RFC.

#ifndef WWLIB_BASE64_H
#define WWLIB_BASE64_H

// Encodes slen bytes; returns the number of characters written (at most
// dlen), without a terminator.
int Base64_Encode(void const *source, int slen, void *dest, int dlen);
// Decodes slen characters; characters outside the alphabet are skipped,
// '=' ends the data. Returns the number of bytes written (at most dlen).
int Base64_Decode(void const *source, int slen, void *dest, int dlen);

#endif
