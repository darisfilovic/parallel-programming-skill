! Fortran scoping rules that differ from C, or that surprise people. See scope.c for the method.
module scope_f
  use, intrinsic :: iso_c_binding, only: c_char, c_int, c_loc, c_null_char, c_null_ptr, c_ptr
  use omp_lib, only: omp_get_num_threads
  implicit none
  private
  public :: scope_fortran

  integer, target :: module_variable = 0

  interface
    subroutine record(p) bind(c, name="record")
      import :: c_ptr
      type(c_ptr), value :: p
    end subroutine record
    subroutine c_expect(name, want_shared, team) bind(c, name="expect")
      import :: c_char, c_int
      character(kind=c_char), intent(in) :: name(*)
      integer(c_int), value :: want_shared, team
    end subroutine c_expect
  end interface

contains

  subroutine scope_fortran() bind(c, name="scope_fortran")
    integer, target :: k
    integer(c_int) :: team

    !$omp parallel default(none) shared(team)
    !$omp single
    team = int(omp_get_num_threads(), c_int)
    !$omp end single
    !$omp end parallel

    ! Unlike in C, a sequential do index inside the construct is private automatically.
    !$omp parallel
    do k = 1, 1
      call record(c_loc(k))
    end do
    !$omp end parallel
    call expect("Fortran: sequential do index", 0_c_int, team)

    !$omp parallel
    call record(c_loc(module_variable))
    !$omp end parallel
    call expect("Fortran: module variable", 1_c_int, team)

    !$omp parallel
    call plain_local()
    !$omp end parallel
    call expect("Fortran: local variable of a routine", 0_c_int, team)

    !$omp parallel
    call initialized_local()
    !$omp end parallel
    call expect("Fortran: local with an initial value (save!)", 1_c_int, team)

    !$omp parallel
    call allocatable_local()
    !$omp end parallel
    call expect("Fortran: local allocatable array", 0_c_int, team)
  end subroutine scope_fortran

  subroutine expect(name, want_shared, team)
    character(len=*), intent(in) :: name
    integer(c_int), intent(in) :: want_shared, team
    call c_expect(name // c_null_char, want_shared, team)
  end subroutine expect

  subroutine plain_local()
    integer, target :: x
    call record(c_loc(x))
  end subroutine plain_local

  subroutine initialized_local()
    ! The initial value gives x the save attribute: one copy for all threads, set once.
    integer, target :: x = 0
    call record(c_loc(x))
  end subroutine initialized_local

  subroutine allocatable_local()
    integer, allocatable, target :: x(:)
    integer :: ierr
    allocate (x(10), stat=ierr)
    ! Every thread must call record, which contains a barrier. A null address fails the rule.
    if (ierr == 0) then
      call record(c_loc(x))
    else
      call record(c_null_ptr)
    end if
  end subroutine allocatable_local

end module scope_f
