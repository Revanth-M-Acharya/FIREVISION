const FILLER_PREFIX =
  /^(Inside [^,]+,\s*|Behind the scenes,\s*|Within moments,\s*|Because [^,]+,\s*|Instead of [^,]+,\s*|With flames [^,]+,\s*|When every second counted,\s*|Meanwhile,?\s*)/i;

/**
 * Formats a narration sentence into pure Hollywood visual-guidance subtitles:
 * - Never displays the entire narration
 * - Strictly 1 to 2 lines maximum
 * - Strictly 7 to 9 words max per line (capped at `maxWordsPerLine = 8`)
 */
export function buildMovieSubtitleLines(
  sentence: string,
  originZone: string,
  maxWordsPerLine = 8
): readonly string[] {
  const cap = Math.max(4, Math.min(9, maxWordsPerLine));
  const stripped = sentence
    .replace(/\s*\([^)]*\)/g, '')
    .replace(FILLER_PREFIX, '')
    .trim();

  const words = stripped
    .replace(/\s*—\s*/g, ' ')
    .split(/\s+/)
    .filter(Boolean);

  if (words.length === 0) {
    return [originZone];
  }

  const line1Words = words.slice(0, cap);
  const remaining = words.slice(cap);

  if (remaining.length === 0) {
    return [line1Words.join(' ')];
  }

  const line2Words = remaining.slice(0, cap);
  const line2Raw = line2Words.join(' ').replace(/[,:;]+$/, '');
  const line2 = /[.!?]$/.test(line2Raw) ? line2Raw : `${line2Raw}.`;
  return [line1Words.join(' '), line2];
}
