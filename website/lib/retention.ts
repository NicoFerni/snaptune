import { DAY, day, dayStart } from "@/lib/days";
import { isDawHost, type StoredInstall, type TelemetryEvent } from "@/lib/telemetry";

// Weekly retention: of the installs first seen in a week, how many had a DAW session in each of
// the weeks after their first one.

const WEEK = 7 * DAY;

export const RETENTION_WEEKS = 8;

/** `active` installs had a session in that week, of the `base` whose week is over and falls
    entirely within the saved events. */
export type RetentionCell = { active: number; base: number };

/** `weeks[0]` is the first week after the install's own first seven days. */
export type RetentionRow = { label: string; installs: number; weeks: RetentionCell[] };

const MONDAY = dayStart("2026-01-05");

/** The Monday, Argentina time, of the week a moment falls in. */
function weekStart(t: number): number {
  return MONDAY + Math.floor((t - MONDAY) / WEEK) * WEEK;
}

function row(label: string, installs: StoredInstall[], sessions: Map<string, number[]>, from: number, now: number): RetentionRow {
  const weeks = Array.from({ length: RETENTION_WEEKS }, (_, i): RetentionCell => {
    const offset = (i + 1) * WEEK;
    const covered = installs.filter((x) => x.first + offset >= from && x.first + offset + WEEK <= now);
    const active = covered.filter((x) => sessions.get(x.id)?.some((t) => t >= x.first + offset && t < x.first + offset + WEEK));
    return { active: active.length, base: covered.length };
  });
  return { label, installs: installs.length, weeks };
}

/** Every install together, then one row per install week (Monday to Sunday), newest first. */
export function buildRetention(installs: StoredInstall[], events: TelemetryEvent[], now: number): { overall: RetentionRow; cohorts: RetentionRow[] } {
  const sessions = new Map<string, number[]>();
  // The list drops its oldest events, so weeks before the oldest one left are unknown, not empty.
  // Only launches date it: an unclean exit carries the time its session began.
  let from = now;
  for (const e of events) {
    if (e.type !== "launch") continue;
    from = Math.min(from, e.t);
    if (!isDawHost(e.host)) continue;
    const times = sessions.get(e.install);
    if (times) times.push(e.t);
    else sessions.set(e.install, [e.t]);
  }

  const cohorts = new Map<number, StoredInstall[]>();
  for (const install of installs) {
    const start = weekStart(install.first);
    const cohort = cohorts.get(start);
    if (cohort) cohort.push(install);
    else cohorts.set(start, [install]);
  }

  return {
    overall: row("All", installs, sessions, from, now),
    cohorts: [...cohorts]
      .sort(([a], [b]) => b - a)
      .map(([start, members]) => row(`${day(start).slice(5)} to ${day(start + 6 * DAY).slice(5)}`, members, sessions, from, now)),
  };
}
