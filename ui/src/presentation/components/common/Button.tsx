import { forwardRef, type ButtonHTMLAttributes } from 'react'

interface ButtonProps extends ButtonHTMLAttributes<HTMLButtonElement> {
  variant?: 'primary' | 'secondary' | 'ghost' | 'danger' | 'mini'
  size?: 'sm' | 'md' | 'lg'
  isLoading?: boolean
  leftIcon?: React.ReactNode
  rightIcon?: React.ReactNode
}

export const Button = forwardRef<HTMLButtonElement, ButtonProps>(
  (
    {
      children,
      variant = 'primary',
      size = 'md',
      isLoading = false,
      leftIcon,
      rightIcon,
      disabled,
      className = '',
      ...props
    },
    ref,
  ) => {
    const baseStyles =
      'inline-flex items-center justify-center font-semibold rounded-xl transition-all duration-150 touch-manipulation select-none'
    const variantStyles = {
      primary: 'bg-white text-black hover:bg-gray-100 disabled:opacity-50',
      secondary: 'bg-gray-800 text-white border border-gray-700 hover:bg-gray-700 disabled:opacity-50',
      ghost: 'bg-transparent text-gray-400 border border-gray-800 hover:text-white hover:border-gray-600 disabled:opacity-50',
      danger: 'bg-red-500 text-white hover:bg-red-400 disabled:opacity-50',
      mini: 'bg-gray-800 text-white border border-gray-700 hover:bg-gray-700 disabled:opacity-50 px-3 py-1.5 text-xs rounded-full',
    }
    const sizeStyles = {
      sm: 'px-3 py-1.5 text-sm min-h-[32px]',
      md: 'px-4 py-2 text-base min-h-[42px]',
      lg: 'px-6 py-3 text-lg min-h-[48px]',
    }

    const classNames = `${baseStyles} ${variantStyles[variant]} ${sizeStyles[size]} ${className}`

    return (
      <button
        ref={ref}
        className={classNames}
        disabled={disabled || isLoading}
        {...props}
      >
        {isLoading ? (
          <span className="w-4 h-4 border-2 border-current border-t-transparent rounded-full animate-spin" />
        ) : (
          <>
            {leftIcon && <span className="mr-2 flex-shrink-0">{leftIcon}</span>}
            {children}
            {rightIcon && <span className="ml-2 flex-shrink-0">{rightIcon}</span>}
          </>
        )}
      </button>
    )
  },
)

Button.displayName = 'Button'