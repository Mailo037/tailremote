// A phone answers within a second or two when the app runs or may run in the background.
const QUIET_MS = 7000;

/**
 * What to do with an answer of `GET /api/phone/ask`. No DOM.
 * `{ url }` opens the phone, `{ failed }` is the text why it ended, `{ text }` is shown while waiting.
 */
export function phoneAskStep(answer, waitedMs) {
  switch (answer?.state) {
    case 'sharing':
      return answer.url ? { url: answer.url } : { failed: 'phoneAskFailed' };
    case 'declined':
      return { failed: 'phoneAskDeclined' };
    case 'gone':
      return { failed: 'phoneAskFailed' };
    case 'seen':
      return { text: 'phoneAskConfirm' };
    default:
      return { text: waitedMs < QUIET_MS ? 'phoneAsking' : 'phoneAskOpen' };
  }
}
