// The browser and the system of a User-Agent header, for lists of who is
// connected. Empty when it names none of the usual ones.
function firstMatch(userAgent: string, names: [string, string][]) {
  return names.find(([token]) => userAgent.includes(token))?.[1] ?? '';
}

export function browserName(userAgent: string) {
  return firstMatch(userAgent, [
    ['Edg/', 'Edge'],
    ['OPR/', 'Opera'],
    ['Firefox/', 'Firefox'],
    ['FxiOS/', 'Firefox'],
    ['Chrome/', 'Chrome'],
    ['CriOS/', 'Chrome'],
    ['Safari/', 'Safari']
  ]);
}

export function systemName(userAgent: string) {
  return firstMatch(userAgent, [
    ['Android', 'Android'],
    ['iPhone', 'iOS'],
    ['iPad', 'iPadOS'],
    ['CrOS', 'ChromeOS'],
    ['Windows', 'Windows'],
    ['Mac OS X', 'macOS'],
    ['Linux', 'Linux']
  ]);
}
