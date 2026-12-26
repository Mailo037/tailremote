import { t } from './i18n.js';
import { switchField } from './panel-stream.js';

const PERMISSIONS = [
  ['input', 'panel.permissionInput', 'pointer'],
  ['clipboard', 'panel.permissionClipboard', 'clipboard'],
  ['files', 'panel.permissionFiles', 'file'],
];

export function renderPermissionsPanel({ content, getPermissions, setPermission }) {
  for (const [key, labelKey, icon] of PERMISSIONS) {
    switchField(content, t(labelKey), Boolean(getPermissions()?.[key]), (on) => setPermission(key, on), {
      hint: t(labelKey + 'Desc'),
      icon,
    });
  }
}
