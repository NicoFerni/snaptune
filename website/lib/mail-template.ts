// The look of mail sent from /admin/mail: the text in the brand's serif, then a signature with the
// logo. Mail clients ignore <style> and web fonts, so everything is inline styles on tables, with
// Georgia standing in for Literata.

const site = "https://getsnaptune.com";
// Served from public/email/. Flattened on white so it stays legible when a client darkens the page.
const logo = `${site}/email/snaptune-logo.png`;

const font = "Literata, Georgia, 'Times New Roman', serif";
const green = "#133621";
const ink = "#1f2a22";
const muted = "#5f6b62";
const gold = "#d9bd4f";

/** Who signs, by the address it's sent from. */
const signers: Record<string, { name: string; role: string }> = {
  nicolas: { name: "Nico Fernandez", role: "Maker of SnapTune" },
  support: { name: "SnapTune Support", role: "Free pitch correction for Mac, Windows and Linux" },
};

export function escapeHtml(s: string): string {
  return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
}

const link = (href: string, label: string) =>
  `<a href="${href}" style="color:${green};text-decoration:underline">${label}</a>`;

// Links and addresses typed in the text become links. Runs on escaped text, so `&` is already `&amp;`.
function autolink(escaped: string): string {
  return escaped.replace(/\bhttps?:\/\/[^\s<]+|\b[\w.+-]+@[\w-]+(?:\.[\w-]+)+\b/g, (match) => {
    // Punctuation that ends the sentence isn't part of the link.
    const [, url, tail] = match.match(/^(.*?)([.,;:!?)]*)$/)!;
    return (url.includes("@") && !url.includes("://") ? link(`mailto:${url}`, url) : link(url, url)) + tail;
  });
}

function paragraphs(text: string): string {
  return text
    .split(/\n\s*\n/)
    .map((p) => p.trim())
    .filter(Boolean)
    .map((p) => `<p style="margin:0 0 16px">${autolink(escapeHtml(p)).replace(/\n/g, "<br>")}</p>`)
    .join("");
}

function signature(from: string): string {
  const local = from.split("@")[0].toLowerCase();
  const who = signers[local] ?? { name: "SnapTune", role: "Free pitch correction for Mac, Windows and Linux" };
  return `
<table role="presentation" cellpadding="0" cellspacing="0" border="0" style="margin-top:8px;border-collapse:collapse">
  <tr><td style="padding:0 0 14px"><div style="width:40px;height:2px;background:${gold};line-height:2px;font-size:0">&nbsp;</div></td></tr>
  <tr><td style="font-family:${font};font-size:15px;font-weight:bold;color:${green};padding:0">${escapeHtml(who.name)}</td></tr>
  <tr><td style="font-family:${font};font-size:13px;color:${muted};padding:2px 0 12px">${escapeHtml(who.role)}</td></tr>
  <tr><td style="padding:0 0 10px"><a href="${site}"><img src="${logo}" width="180" height="31" alt="SnapTune" style="display:block;border:0;outline:none;width:180px;height:31px"></a></td></tr>
  <tr><td style="font-family:${font};font-size:13px;color:${muted};padding:0">${link(site, "getsnaptune.com")} &middot; ${link(`mailto:${from}`, escapeHtml(from))}</td></tr>
  <tr><td style="font-family:${font};font-size:12px;font-style:italic;color:${muted};padding:4px 0 0">Tuned to 0&cent;. Priced at 0&cent;.</td></tr>
</table>`;
}

/** The HTML of an outgoing email: the text, the signature, then whatever is quoted or forwarded. */
export function emailHtml({ text, from, quote }: { text: string; from: string; quote?: string }): string {
  const body = `
<div style="font-family:${font};font-size:15px;line-height:1.6;color:${ink}">
  <table role="presentation" cellpadding="0" cellspacing="0" border="0" style="max-width:600px;border-collapse:collapse">
    <tr><td style="font-family:${font};font-size:15px;line-height:1.6;color:${ink};padding:0">${paragraphs(text)}${signature(from)}</td></tr>
  </table>
</div>`;
  // The original keeps its own look: it goes after our wrapper, not inside it.
  return quote ? `${body}<br><div style="font-family:Arial,sans-serif;font-size:13px;color:#444">${quote}</div>` : body;
}
