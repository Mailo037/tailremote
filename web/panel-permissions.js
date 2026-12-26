import { t } from './i18n.js';
import { el, segmentedField } from './panel-stream.js';

const PERMISSIONS = [
  ['input', 'panel.permissionInput'],
  ['clipboard', 'panel.permissionClipboard'],
  ['files', 'panel.permissionFiles'],
];

export function renderPermissionsPanel({ content, getPermissions, setPermission }) {
  const card = el('div', null, 'permissionsCard');
  card.append(el('div', t('panel.permissionsTitle'), 'permissionsTitle'));
  card.append(el('p', t('panel.permissionsDesc'), 'sub permissionsDesc'));

  for (const [key, labelKey] of PERMISSIONS) {
    const row = el('div', null, 'permissionsRow');
    const copy = el('div', null, 'permissionsCopy');
    copy.append(el('div', t(labelKey), 'permissionsLabel'));
    copy.append(el('div', t(labelKey + 'Desc'), 'permissionsHint'));
    row.append(copy);
    const value = Boolean(getPermissions()?.[key]);
    const control = segmentedField(
      row,
      t('panel.permissionToggle', { permission: t(labelKey) }),
      [['off', t('panel.off')], ['on', t('panel.on')]],
      value ? 'on' : 'off',
      (next) => setPermission(key, next === 'on'),
    );
    control.classList.add('permissionControl');
    card.append(row);
  }
  content.append(card);
}
