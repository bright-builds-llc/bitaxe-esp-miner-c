import { ComponentFixture, TestBed } from '@angular/core/testing';

import { EditComponent } from './edit.component';
import { provideHttpClient } from '@angular/common/http';
import { provideToastr } from 'ngx-toastr';
import { provideRouter } from '@angular/router';
import { FormControl, FormGroup } from '@angular/forms';
import { of } from 'rxjs';
import { LiveDataService } from '../../services/live-data.service';
import { SystemApiService } from '../../services/system.service';

describe('EditComponent', () => {
  let component: EditComponent;
  let fixture: ComponentFixture<EditComponent>;
  const updateSystem = jasmine.createSpy('updateSystem').and.returnValue(of({}));

  beforeEach(() => {
    TestBed.configureTestingModule({
      imports: [EditComponent],
      providers: [
        provideHttpClient(), provideToastr(), provideRouter([]),
        { provide: LiveDataService, useValue: { info$: of({
          display: 'ST7789 (320x170)', displayHeartbeat: 0, displayTimeout: -1, statsFrequency: 0,
          heartbeatFps: 0, heartbeatSpeed: 1
        }) } },
        { provide: SystemApiService, useValue: {
          getAsicSettings: () => of({ frequencyOptions: [], voltageOptions: [] }), updateSystem
        } }
      ]
    });
    fixture = TestBed.createComponent(EditComponent);
    component = fixture.componentInstance;
    fixture.detectChanges();
  });

  it('should create', () => {
    expect(component).toBeTruthy();
  });

  it('loads Off on a fixed display without requesting a restart', () => {
    const select: HTMLSelectElement = fixture.nativeElement.querySelector('#displayHeartbeat');
    expect(select.selectedOptions[0].text).toBe('Off');
    expect(fixture.nativeElement.querySelector('#heartbeatFps')).toBeNull();
    expect(component.isRestartRequired).toBeFalse();
  });

  for (const [style, name] of ['Off', 'Rotating spinner', 'Breathing dot', 'Traveling dot', 'Pixel heartbeat', 'Wave', 'Spiral', 'Barred spiral galaxy'].entries()) {
    it(`saves ${name} as a number without restarting`, () => {
      // Arrange
      const select: HTMLSelectElement = fixture.nativeElement.querySelector('#displayHeartbeat');
      updateSystem.calls.reset();
      component.form.patchValue({ displayHeartbeat: style === 0 ? 1 : 0 });

      // Act
      select.selectedIndex = Array.from(select.options).findIndex(option => option.text === name);
      select.dispatchEvent(new Event('change'));
      component.updateSystem();

      // Assert
      expect(updateSystem).toHaveBeenCalledOnceWith('', jasmine.objectContaining({ displayHeartbeat: style }));
      expect(component.savedChanges).toBeFalse();
    });
  }

  it('saves independent rate and speed choices without a restart', () => {
    // Arrange
    component.form.patchValue({ displayHeartbeat: 1 });
    fixture.detectChanges();
    updateSystem.calls.reset();
    const fps: HTMLSelectElement = fixture.nativeElement.querySelector('#heartbeatFps');
    const speed: HTMLSelectElement = fixture.nativeElement.querySelector('#heartbeatSpeed');
    expect(fps.selectedOptions[0].text).toBe('Automatic');
    expect(speed.selectedOptions[0].text).toBe('Normal');

    // Act
    fps.selectedIndex = Array.from(fps.options).findIndex(option => option.text === '15 FPS');
    fps.dispatchEvent(new Event('change'));
    speed.selectedIndex = Array.from(speed.options).findIndex(option => option.text === 'Slow');
    speed.dispatchEvent(new Event('change'));
    component.updateSystem();

    // Assert
    expect(updateSystem).toHaveBeenCalledOnceWith('', jasmine.objectContaining({ heartbeatFps: 15, heartbeatSpeed: 0 }));
    expect(component.savedChanges).toBeFalse();
  });

  it('omits the setting for older miners', () => {
    // Arrange
    component.form.patchValue({ displayHeartbeat: null, heartbeatFps: null, heartbeatSpeed: null });
    updateSystem.calls.reset();

    // Act
    fixture.detectChanges();
    component.updateSystem();

    // Assert
    expect(fixture.nativeElement.querySelector('#displayHeartbeat')).toBeNull();
    expect('displayHeartbeat' in updateSystem.calls.mostRecent().args[1]).toBeFalse();
    expect('heartbeatFps' in updateSystem.calls.mostRecent().args[1]).toBeFalse();
    expect('heartbeatSpeed' in updateSystem.calls.mostRecent().args[1]).toBeFalse();
  });

  it('should not offer the fixed ST7789 display as a selectable option', () => {
    expect(component.displays).not.toContain('ST7789 (320x170)');
  });

  it('should treat a fixed ST7789 display as non-configurable', () => {
    component.form = new FormGroup({
      display: new FormControl('ST7789 (320x170)')
    });

    expect(component.isDisplayConfigurable).toBeFalse();
  });
});
