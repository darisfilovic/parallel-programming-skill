! Fortran view of a C row-major block: C u[j][i] (i fastest) is Fortran u(i+1, j+1), because
! Fortran is column major (first index fastest). No copy and no transpose are needed.
subroutine row_sums(u, nx, ny, s) bind(c, name="row_sums")
  use, intrinsic :: iso_c_binding, only: c_double, c_int
  implicit none
  integer(c_int), value :: nx, ny
  real(c_double), intent(in) :: u(nx, ny)
  real(c_double), intent(out) :: s(ny)
  integer :: j
  do j = 1, ny
    s(j) = sum(u(:, j))
  end do
end subroutine row_sums
