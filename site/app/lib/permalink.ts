/* A permalink carries the source in the query string, base64url encoded so the URL survives a copy
   without percent-escaping every newline. The playground writes it and the docs code blocks link to
   it, so both sides share this encoding. */

export function encodeSource(text: string): string {
  const bytes = new TextEncoder().encode(text)
  let binary = ''
  for (const byte of bytes) binary += String.fromCharCode(byte)
  return btoa(binary).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '')
}

export function decodeSource(value: string): string {
  const padded = value.replace(/-/g, '+').replace(/_/g, '/')
  const binary = atob(padded + '='.repeat((4 - (padded.length % 4)) % 4))
  const bytes = Uint8Array.from(binary, character => character.charCodeAt(0))
  return new TextDecoder().decode(bytes)
}

/* Absolute or relative link to the playground for a snippet. */
export function playgroundHref(text: string, absolute = false): string {
  const query = `?code=${encodeSource(text)}`
  return absolute ? `${location.origin}/playground${query}` : `/playground${query}`
}
