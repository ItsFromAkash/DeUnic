import type { HTMLAttributes } from 'react'

type ContentAreaProps = HTMLAttributes<HTMLElement>

export function ContentArea({ children, className = '', ...props }: ContentAreaProps) {
  return (
    <section
      className={`
        min-w-0 min-h-0 overflow-y-auto overscroll-contain scrollbar-gutter-stable
        lg:max-w-[1120px] lg:mx-auto lg:p-8 lg:pb-12
        ${className}
      `}
      {...props}
    >
      {children}
    </section>
  )
}