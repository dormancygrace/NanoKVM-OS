export type UpsBadge = { key: string; tone: 'success' | 'warning' | 'danger' };

// What a UPS says about itself (ups.status of Network UPS Tools, flags with
// spaces between) as the badges to show, dashboard.ups.<key> each: where the
// power comes from first, then all that wants attention. A battery that is low
// on mains is charging after an outage; without mains it is about to end.
// Empty for flags that say none of this.
export function upsBadges(status: string | undefined): UpsBadge[] {
  const flags = new Set(status?.split(/\s+/));
  const badges: UpsBadge[] = [];
  const add = (flag: string, key: string, tone: UpsBadge['tone']) => {
    if (flags.has(flag)) badges.push({ key, tone });
  };
  if (flags.has('OB')) add('OB', 'onBattery', 'warning');
  else add('OL', 'online', 'success');
  add('LB', 'lowBattery', flags.has('OL') && !flags.has('OB') ? 'warning' : 'danger');
  add('OFF', 'outputOff', 'danger');
  add('BYPASS', 'bypass', 'warning');
  add('OVER', 'overload', 'danger');
  add('RB', 'replaceBattery', 'danger');
  add('FSD', 'shutdown', 'danger');
  add('ALARM', 'alarm', 'danger');
  return badges;
}
