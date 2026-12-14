// ATX power control (System > Device) as GET /api/vm/hardware and the live
// status report it.
// A server from before the switch answers only {version} and always offers
// the power button, so a missing field counts as on.
export function atxFromHardware(data: { atx?: boolean } | null | undefined): boolean {
  return data?.atx !== false;
}

// The host's LEDs as the live status reports them: a server from before the
// two switches reports only atx, which switched both.
export function atxLedsFromStatus(status: {
  atx?: boolean;
  atxLeds?: boolean;
}): boolean | undefined {
  return status.atxLeds ?? status.atx;
}

// A server from before the switch has no /api/vm/atx: the setting is not
// shown there rather than as a failure.
export function isMissingEndpoint(error: unknown): boolean {
  return (error as { response?: { status?: number } } | null)?.response?.status === 404;
}
