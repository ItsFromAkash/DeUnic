import { Button, Icon, type IconName } from '@/presentation/components/common'
import type { ViewName } from '@/domain/types'

interface SidebarProps {
  activeView: ViewName
  devicesCount: number
  selectedItemsCount: number
  attentionCount: number
  activeTransferCount: number
  isAndroid: boolean
  accountEmail: string
  onViewChange: (view: ViewName) => void
  onOpenAccount: () => void
}

export function Sidebar({
  activeView,
  devicesCount,
  selectedItemsCount,
  attentionCount,
  activeTransferCount,
  isAndroid,
  accountEmail,
  onViewChange,
  onOpenAccount,
}: SidebarProps) {
  const navItems = [
    { id: 'devices', label: 'Devices', icon: 'MonitorSmartphone', count: devicesCount },
    { id: 'send', label: 'Send', icon: 'Send', count: selectedItemsCount },
    { id: 'receive', label: 'Receive', icon: 'Upload', count: attentionCount },
    { id: 'transfers', label: 'Transfers', icon: 'RefreshCw', count: activeTransferCount },
    ...(isAndroid ? [{ id: 'gallery', label: 'Gallery', icon: 'Images', count: 0 }] : []),
    { id: 'settings', label: 'Settings', icon: 'Settings', count: 0 },
  ] as const

  return (
    <aside className="w-64 flex flex-col gap-6 min-h-0 p-4 border-r border-gray-800 bg-gray-950 hidden lg:flex">
      <Button
        variant="ghost"
        className="w-full justify-start gap-3 px-2"
        onClick={() => onViewChange('devices')}
      >
        <span className="flex items-center justify-center w-8 h-8 rounded-xl bg-gray-800 border border-gray-700">
          <Icon name="MonitorSmartphone" size={20} />
        </span>
        <span className="font-bold text-lg text-white">DeUnic</span>
      </Button>

      <nav className="flex-1 flex flex-col gap-1" aria-label="File sharing">
        {navItems.map((item) => (
          <Button
            key={item.id}
            variant={activeView === item.id ? 'primary' : 'ghost'}
            className="w-full justify-start gap-3 px-3"
            onClick={() => onViewChange(item.id as ViewName)}
          >
            <Icon name={item.icon as IconName} size={18} />
            <span className="font-medium">{item.label}</span>
            {item.count > 0 && (
              <span className="ml-auto px-2 py-0.5 text-xs font-bold bg-white text-black rounded-full min-w-[20px] text-center">
                {item.count}
              </span>
            )}
          </Button>
        ))}
      </nav>

      <Button
        variant="ghost"
        className="w-full justify-start gap-3 px-2 mt-auto"
        onClick={onOpenAccount}
        aria-label="Account settings"
      >
        <span className="flex items-center justify-center flex-shrink-0 w-9 h-9 rounded-full bg-gray-800 text-white font-bold">
          {accountEmail ? accountEmail.charAt(0).toUpperCase() : <Icon name="User" size={16} />}
        </span>
        <div className="min-w-0 flex-1 text-left">
          <strong className="block text-white truncate">{accountEmail || 'Guest'}</strong>
          <small className="text-gray-500 truncate block">
            {accountEmail ? 'Signed in · optional' : 'No account · sign in (optional)'}
          </small>
        </div>
        <Icon name="ChevronRight" size={16} />
      </Button>
    </aside>
  )
}