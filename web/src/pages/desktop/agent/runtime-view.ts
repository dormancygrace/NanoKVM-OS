import type { TFunction } from 'i18next';

import type { AgentRunState, AgentRuntimeStatus, AgentTransportState } from '@/jotai/agent.ts';
import type { AIControlMode, AIControlStatus } from '@/jotai/ai-control.ts';

type AgentSidebarMode = 'loading' | 'install' | 'model' | 'chat';

type AgentControlPrimaryAction = 'grant' | 'release' | 'none';

type AgentControlViewModel = {
  mode: AIControlMode;
  label: string;
  description: string;
  canDeviceWrite: boolean;
  isTransitioning: boolean;
  isActionPending: boolean;
  primaryAction: AgentControlPrimaryAction;
  primaryActionLabel: string;
  severity: 'success' | 'warning' | 'neutral' | 'info';
};

type AgentControlViewModelOptions = {
  aiControlStatus: AIControlStatus | null;
  runtimeStatus: AgentRuntimeStatus | null;
  isReleasingControl: boolean;
  t: TFunction;
};

export function isAgentRuntimeInstalling(runtimeStatus: AgentRuntimeStatus | null | undefined) {
  return runtimeStatus?.installing === true || runtimeStatus?.status === 'installing';
}

export function getAgentSidebarMode(
  runtimeStatus: AgentRuntimeStatus | null,
  isInitializing: boolean
): AgentSidebarMode {
  if (isInitializing || !runtimeStatus) {
    return 'loading';
  }
  if (runtimeStatus?.installed === false) {
    return 'install';
  }
  if (runtimeStatus?.model_configured === false) {
    return 'model';
  }
  return 'chat';
}

export function canConnectGateway(runtimeStatus: AgentRuntimeStatus | null) {
  if (!runtimeStatus) {
    return false;
  }

  if (isAgentRuntimeInstalling(runtimeStatus)) {
    return false;
  }

  if (runtimeStatus.installed === false || runtimeStatus.model_configured === false) {
    return false;
  }

  if (runtimeStatus.transitioning === true || runtimeStatus.control?.transitioning === true) {
    return false;
  }

  const canChat =
    runtimeStatus.capabilities?.chat ??
    (runtimeStatus.ready === true && runtimeStatus.control_mode !== 'mcp');

  return runtimeStatus.ready === true && canChat;
}

export function getAgentSidebarStatusColor(
  runtimeStatus: AgentRuntimeStatus | null,
  transportState: AgentTransportState,
  runState: AgentRunState,
  isInitializing: boolean
) {
  if (isInitializing || !runtimeStatus) {
    return '#38bdf8';
  }

  if (isAgentRuntimeInstalling(runtimeStatus) || transportState === 'connecting') {
    return '#38bdf8';
  }

  if (runtimeStatus.installed === false || runtimeStatus.model_configured === false) {
    return '#f59e0b';
  }

  if (runtimeStatus.ready !== true || transportState === 'error') {
    return '#ef4444';
  }

  if (transportState === 'disconnected') {
    return '#f59e0b';
  }

  if (transportState === 'connected' && runState === 'busy') {
    return '#38bdf8';
  }

  return '#22c55e';
}

export function getAgentSidebarConnectionLabel(
  runtimeStatus: AgentRuntimeStatus | null,
  transportState: AgentTransportState,
  runState: AgentRunState,
  isInitializing: boolean,
  t: TFunction
) {
  if (isInitializing || !runtimeStatus) {
    return t('picoclaw.connection.runtime.checking');
  }

  if (isAgentRuntimeInstalling(runtimeStatus)) {
    return t('picoclaw.install.installing');
  }

  if (runtimeStatus.installed === false) {
    return t('picoclaw.install.requiredTitle');
  }

  if (runtimeStatus.model_configured === false) {
    return t('picoclaw.model.requiredTitle');
  }

  if (runtimeStatus.ready !== true) {
    switch (runtimeStatus.status) {
      case 'restoring':
        return t('picoclaw.connection.runtime.restoring');
      case 'checking':
        return t('picoclaw.connection.runtime.checking');
      case 'blocked_by_mcp':
        return t('picoclaw.connection.runtime.blockedByMCP');
      case 'config_error':
        return t('picoclaw.connection.runtime.configError');
      case 'unavailable':
        return t('picoclaw.connection.runtime.unavailable');
      case 'stopped':
      case 'installed':
      case 'ready':
      default:
        return t('picoclaw.connection.runtime.stopped');
    }
  }

  const controlMode = runtimeStatus.control?.mode ?? runtimeStatus.control_mode;
  const canControl =
    runtimeStatus.control?.can_control ??
    (runtimeStatus.control_mode === 'agent' && runtimeStatus.transitioning !== true);
  if (controlMode === 'mcp' && !canControl) {
    return t('picoclaw.connection.runtime.blockedByMCP');
  }
  if (controlMode === 'off' && !canControl) {
    return t('picoclaw.control.off');
  }

  if (transportState === 'connected') {
    return `${t('picoclaw.connection.transport.connected')} · ${t(`picoclaw.connection.run.${runState}`)}`;
  }

  if (transportState === 'connecting') {
    return t('picoclaw.connection.transport.connecting');
  }

  if (transportState === 'error') {
    return t('picoclaw.connection.runtime.unavailable');
  }

  if (transportState === 'disconnected') {
    return t('picoclaw.connection.transport.disconnected');
  }

  return t('picoclaw.connection.runtime.ready');
}

export function deriveAgentControlViewModel({
  aiControlStatus,
  runtimeStatus,
  isReleasingControl,
  t
}: AgentControlViewModelOptions): AgentControlViewModel {
  const mode =
    runtimeStatus?.control?.mode ?? runtimeStatus?.control_mode ?? aiControlStatus?.mode ?? 'off';
  const backendTransitioning =
    runtimeStatus?.control?.transitioning ??
    runtimeStatus?.transitioning ??
    aiControlStatus?.transitioning ??
    false;
  const isTransitioning = isReleasingControl || backendTransitioning;
  const runtimeCanDeviceWrite = runtimeStatus
    ? (runtimeStatus.control?.can_control ??
      (runtimeStatus.control_mode === 'agent' && runtimeStatus.transitioning !== true))
    : undefined;
  const canDeviceWrite =
    !isReleasingControl && (runtimeCanDeviceWrite ?? aiControlStatus?.canControlAgent ?? false);
  const primaryAction: AgentControlPrimaryAction = isTransitioning
    ? 'none'
    : canDeviceWrite
      ? 'release'
      : 'grant';
  const primaryActionLabel = isReleasingControl
    ? t('picoclaw.control.releasing')
    : backendTransitioning
      ? t('picoclaw.control.switching')
      : canDeviceWrite
        ? t('picoclaw.control.release')
        : t('picoclaw.control.grant');

  if (isReleasingControl) {
    return {
      mode,
      label: t('picoclaw.control.releasingLabel'),
      description: t('picoclaw.control.releasingDescription'),
      canDeviceWrite: false,
      isTransitioning: true,
      isActionPending: true,
      primaryAction,
      primaryActionLabel,
      severity: 'info'
    };
  }

  if (backendTransitioning) {
    return {
      mode,
      label: t('picoclaw.control.transitioning'),
      description: t('picoclaw.control.transitioningDescription'),
      canDeviceWrite: false,
      isTransitioning: true,
      isActionPending: true,
      primaryAction,
      primaryActionLabel,
      severity: 'info'
    };
  }

  if (mode === 'agent') {
    return {
      mode,
      label: t('picoclaw.control.picoclaw'),
      description: t('picoclaw.control.picoclawDescription'),
      canDeviceWrite,
      isTransitioning: false,
      isActionPending: false,
      primaryAction,
      primaryActionLabel,
      severity: 'success'
    };
  }

  if (mode === 'mcp') {
    return {
      mode,
      label: t('picoclaw.control.mcp'),
      description: t('picoclaw.control.mcpDescription'),
      canDeviceWrite: false,
      isTransitioning: false,
      isActionPending: false,
      primaryAction,
      primaryActionLabel,
      severity: 'warning'
    };
  }

  return {
    mode,
    label: t('picoclaw.control.off'),
    description: t('picoclaw.control.offDescription'),
    canDeviceWrite: false,
    isTransitioning: false,
    isActionPending: false,
    primaryAction,
    primaryActionLabel,
    severity: 'neutral'
  };
}
